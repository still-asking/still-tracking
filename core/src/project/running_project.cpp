// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "project/running_project.hpp"

#include <algorithm>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <stilltracking/messages.hpp>
#include <utility>
#include <vector>

#include "graph/graph.hpp"
#include "graph/setting.hpp"
#include "operators/registry.hpp"
#include "project/build.hpp"
#include "project/create.hpp"
#include "project/project_file.hpp"
#include "project/project_json.hpp"
#include "project/to_space.hpp"

namespace stilltracking::project {

namespace {

constexpr logging::Logger logger = logging::Logger{"project"};
constexpr logging::Event project_changed = logging::Event{"project_changed"};
constexpr logging::Event save_failed = logging::Event{"save_failed"};

std::optional<graph::Refusal> edit(
    graph::LiveScheduler& scheduler,
    const std::function<std::optional<graph::Refusal>(graph::Graph&)>& change) {
  std::optional<graph::Refusal> refusal;
  scheduler.edit([&](graph::Graph& graph) { refusal = change(graph); });
  return refusal;
}

// the name of a node in the log
std::string kind_of(const Operator& /*op*/) {
  return "operator";
}

std::string kind_of(const Source& /*source*/) {
  return "source";
}

Json write_node(const Operator& op) {
  return write_operator(op);
}

Json write_node(const Source& source) {
  return write_source(source);
}

graph::Refusal unknown_space(const std::string& id) {
  return graph::Refusal{.code = "unknown_space",
                        .message = std::format("space '{}' could not be found", id),
                        .field = "space"};
}

}  // namespace

RunningProject::RunningProject(OpenedProject opened, devices::ConnectedDevices& connected_devices,
                               std::function<void(const Project&)> on_change)
    : path_(std::move(opened.path)),
      problem_(std::move(opened.problem)),
      on_change_(std::move(on_change)),
      drivers_(std::move(opened.drivers)),
      connected_devices_(connected_devices),
      project_(std::move(opened.project)) {
  for (auto& [space, built] : opened.graphs) {
    schedulers_[space].edit([&](graph::Graph& graph) { graph = std::move(built); });
  }
}

std::variant<Answer, graph::Refusal> RunningProject::execute(const Command& command,
                                                             const std::string& session) {
  const std::scoped_lock lock(mutex_);
  if (problem_) {
    return graph::Refusal{
        .code = "project_not_loaded",
        .message = std::format("the project file cannot be used: {}", problem_->message),
        .field = ""};
  }

  auto result = std::visit([&](const auto& change) { return apply(change); }, command.change);
  if (auto* refusal = std::get_if<graph::Refusal>(&result)) {
    return std::move(*refusal);
  }
  auto& applied = std::get<Applied>(result);
  ++project_.revision;
  update_linked_sources();

  auto save_problem = save(project_, path_);
  applied.log["revision"] = project_.revision;
  applied.log["session"] = session;
  logger.info(project_changed, "project changed", applied.log);
  if (save_problem) {
    logger.error(save_failed, save_problem->message, {{"revision", project_.revision}});
  }
  if (on_change_) {
    on_change_(project_);
  }
  return Answer{.revision = project_.revision,
                .created_id = std::move(applied.created_id),
                .save_problem = std::move(save_problem)};
}

Project RunningProject::project() const {
  const std::scoped_lock lock(mutex_);
  return project_;
}

std::map<std::string, SourceState> RunningProject::source_states() const {
  const std::scoped_lock lock(mutex_);
  const auto connected = connected_devices_.list();
  const auto state_of = [&](const Source& source) {
    if (!source.device) {
      return SourceState::no_device;
    }
    const auto& link = *source.device;
    const bool online = std::ranges::any_of(connected, [&](const auto& device) {
      return device.program == link.program && device.key == link.key && device.health &&
             device.health->connection == driver::ConnectionState::connected;
    });
    if (!online) {
      return SourceState::offline;
    }
    return source.pose ? SourceState::online : SourceState::not_placed;
  };

  std::map<std::string, SourceState> states;
  for (const auto& space : project_.spaces) {
    for (const auto& source : space.sources) {
      states[source.id] = state_of(source);
    }
  }
  return states;
}

void RunningProject::on_driver_connected(const driver::ConnectRequest& driver) {
  const std::scoped_lock lock(mutex_);
  for (const auto& space : project_.spaces) {
    for (const auto& source : space.sources) {
      if (source.device && source.device->program == driver.program &&
          std::ranges::find(driver.devices, source.device->key, &driver::Device::key) !=
              driver.devices.end()) {
        send_all_settings(source);
      }
    }
  }
  update_linked_sources();
}

std::optional<graph::Refusal> RunningProject::on_driver_data(
    std::span<const std::uint8_t> message) {
  const graph::Refusal broken{
      .code = "invalid_data", .message = "a binary message cannot be read", .field = ""};
  const auto envelope = messages::read_envelope(message);
  if (!envelope) {
    return broken;
  }

  LinkedSource source;
  {
    const std::scoped_lock lock(linked_sources_mutex_);
    const auto found = linked_sources_.find(envelope->stream);
    if (found == linked_sources_.end()) {
      return std::nullopt;
    }
    source = found->second;
  }

  const auto* content = messages::read_content<messages::Detections>(message);
  if (content == nullptr) {
    return broken;
  }
  messages::DetectionsData data{
      .source = source.id, .coordinate_system = source.space, .detections = {}};
  for (const auto* detection : *content->detections()) {
    data.detections.push_back(to_space(
        {.position = *detection->position(), .covariance = *detection->covariance()}, source.pose));
  }
  send(source.id,
       {.output = std::string(data_type_name(graph::DataType::detections)),
        .message = std::make_shared<const graph::Message>(
            graph::Message{.time = envelope->time, .data = std::move(data)})},
       source.space);
  return std::nullopt;
}

void RunningProject::send(const std::string& source, const graph::Result& result,
                          const std::string& space) {
  const auto scheduler = schedulers_.find(space);
  if (scheduler != schedulers_.end()) {
    scheduler->second.send(source, result);
  }
}

std::variant<RunningProject::FoundOperator, graph::Refusal> RunningProject::find_operator(
    const std::string& id, const std::string& field) {
  for (auto& space : project_.spaces) {
    const auto found = std::ranges::find(space.operators, id, &Operator::id);
    if (found != space.operators.end()) {
      return FoundOperator{.space = &space, .op = &*found};
    }
  }
  return graph::Refusal{.code = "unknown_operator",
                        .message = std::format("operator '{}' could not be found", id),
                        .field = field};
}

std::variant<RunningProject::FoundNode, graph::Refusal> RunningProject::find_node(
    const std::string& id) {
  for (auto& space : project_.spaces) {
    const auto op = std::ranges::find(space.operators, id, &Operator::id);
    if (op != space.operators.end()) {
      return FoundNode{.space = &space, .node = &*op};
    }
    const auto source = std::ranges::find(space.sources, id, &Source::id);
    if (source != space.sources.end()) {
      return FoundNode{.space = &space, .node = &*source};
    }
  }
  return graph::Refusal{.code = "unknown_operator",
                        .message = std::format("operator or source '{}' could not be found", id),
                        .field = "id"};
}

std::variant<Source*, graph::Refusal> RunningProject::find_source(const std::string& id) {
  auto found = find_node(id);
  if (const auto* found_node = std::get_if<FoundNode>(&found)) {
    if (auto* const* source = std::get_if<Source*>(&found_node->node)) {
      return *source;
    }
  }
  return graph::Refusal{.code = "unknown_source",
                        .message = std::format("source '{}' could not be found", id),
                        .field = "id"};
}

std::vector<graph::SettingDescription> RunningProject::settings_of(const Operator& op) const {
  return operators::settings_of(op.type);
}

std::vector<graph::SettingDescription> RunningProject::settings_of(const Source& source) const {
  const auto* model = driver::find_model(drivers_, source.model);
  return model == nullptr ? std::vector<graph::SettingDescription>{} : model->settings;
}

void RunningProject::send_all_settings(const Source& source) {
  if (!source.device) {
    return;
  }
  auto settings = source.settings;
  // merge only adds the settings that are missing
  settings.merge(graph::default_settings(settings_of(source)));
  connected_devices_.send_settings({.program = source.device->program, .key = source.device->key},
                                   settings);
}

void RunningProject::update_linked_sources() {
  std::map<std::uint32_t, LinkedSource> updated;
  const auto connected = connected_devices_.list();
  for (const auto& space : project_.spaces) {
    for (const auto& source : space.sources) {
      // targets that come from a device are not used yet
      if (source.type != graph::DataType::detections || !source.device || !source.pose) {
        continue;
      }
      const auto& link = *source.device;
      const LinkedSource linked{.id = source.id, .space = space.id, .pose = *source.pose};
      for (const auto& device : connected) {
        if (device.program != link.program || device.key != link.key) {
          continue;
        }
        for (const auto& stream : device.streams) {
          if (stream.key == link.stream) {
            updated[stream.number] = linked;
          }
        }
      }
    }
  }

  const std::scoped_lock lock(linked_sources_mutex_);
  linked_sources_ = std::move(updated);
}

RunningProject::ApplyResult RunningProject::apply(const AddOperator& change) {
  const auto space = std::ranges::find(project_.spaces, change.space, &Space::id);
  if (space == project_.spaces.end()) {
    return unknown_space(change.space);
  }

  const Operator op{.id = create_identifier(),
                    .name = change.name,
                    .type = change.type,
                    .canvas = change.canvas,
                    .settings = graph::default_settings(operators::settings_of(change.type))};
  auto node = create_node(op);
  if (auto* refusal = std::get_if<graph::Refusal>(&node)) {
    return std::move(*refusal);
  }
  if (auto refusal = edit(schedulers_.at(space->id), [&](graph::Graph& graph) {
        return graph.add(op.id, std::get<graph::Node>(std::move(node)));
      })) {
    return *std::move(refusal);
  }

  space->operators.push_back(op);
  return Applied{
      .created_id = op.id,
      .log = {{"change", "add_operator"}, {"operator", op.id}, {"value", write_operator(op)}}};
}

RunningProject::ApplyResult RunningProject::apply(const AddSource& change) {
  const auto space = std::ranges::find(project_.spaces, change.space, &Space::id);
  if (space == project_.spaces.end()) {
    return unknown_space(change.space);
  }

  Source source{.id = create_identifier(),
                .name = change.name,
                .type = change.type,
                .canvas = change.canvas,
                .model = change.model};
  source.settings = graph::default_settings(settings_of(source));
  if (auto refusal = check_source(source, drivers_)) {
    return *std::move(refusal);
  }
  if (auto refusal = edit(schedulers_.at(space->id), [&](graph::Graph& graph) {
        return graph.add(source.id, create_source_node(source));
      })) {
    return *std::move(refusal);
  }

  space->sources.push_back(source);
  return Applied{
      .created_id = source.id,
      .log = {{"change", "add_source"}, {"source", source.id}, {"value", write_source(source)}}};
}

RunningProject::ApplyResult RunningProject::apply(const PlaceSource& change) {
  auto found = find_source(change.id);
  if (auto* refusal = std::get_if<graph::Refusal>(&found)) {
    return std::move(*refusal);
  }
  if (auto refusal = check_pose(change.pose)) {
    return *std::move(refusal);
  }

  const auto previous = std::exchange(std::get<Source*>(found)->pose, change.pose);
  return Applied{.log = {{"change", "place_source"},
                         {"source", change.id},
                         {"previous", previous ? write_pose(*previous) : Json()},
                         {"value", write_pose(change.pose)}}};
}

RunningProject::ApplyResult RunningProject::apply(const ChangeModel& change) {
  auto found = find_source(change.id);
  if (auto* refusal = std::get_if<graph::Refusal>(&found)) {
    return std::move(*refusal);
  }
  auto& source = *std::get<Source*>(found);

  Source changed = source;
  changed.model = change.model;
  changed.device.reset();
  const auto descriptions = settings_of(changed);
  std::erase_if(changed.settings, [&](const auto& setting) {
    return graph::check_settings(descriptions, {setting}).has_value();
  });
  // merge only adds the settings that are missing
  changed.settings.merge(graph::default_settings(descriptions));
  // the type of the source stays, so its connections are still valid
  if (auto refusal = check_source(changed, drivers_)) {
    return *std::move(refusal);
  }

  const auto previous = std::exchange(source, std::move(changed));
  return Applied{.log = {{"change", "change_model"},
                         {"source", source.id},
                         {"previous", write_source(previous)},
                         {"value", write_source(source)}}};
}

RunningProject::ApplyResult RunningProject::apply(const LinkDevice& change) {
  auto found = find_source(change.id);
  if (auto* refusal = std::get_if<graph::Refusal>(&found)) {
    return std::move(*refusal);
  }
  auto& source = *std::get<Source*>(found);

  const auto connected = connected_devices_.list();
  const auto device = std::ranges::find_if(connected, [&](const auto& candidate) {
    return candidate.program == change.device.program && candidate.key == change.device.key;
  });
  if (device == connected.end()) {
    return graph::Refusal{.code = "device_not_connected",
                          .message = std::format("device '{}' is not connected", change.device.key),
                          .field = "device/key"};
  }
  if (device->program != source.model.program || device->model != source.model.key) {
    return graph::Refusal{
        .code = "other_model",
        .message = std::format("device '{}' is a '{}', and the source needs a '{}'", device->key,
                               device->model, source.model.key),
        .field = "device/key"};
  }

  Source changed = source;
  changed.device = change.device;
  if (auto refusal = check_source(changed, drivers_)) {
    return *std::move(refusal);
  }
  if (auto refusal = check_stream_is_free(changed, project_)) {
    return *std::move(refusal);
  }

  const auto previous = std::exchange(source.device, change.device);
  send_all_settings(source);
  return Applied{.log = {{"change", "link_device"},
                         {"source", source.id},
                         {"previous", previous ? write_device(*previous) : Json()},
                         {"value", write_device(change.device)}}};
}

RunningProject::ApplyResult RunningProject::apply(const UnlinkDevice& change) {
  auto found = find_source(change.id);
  if (auto* refusal = std::get_if<graph::Refusal>(&found)) {
    return std::move(*refusal);
  }
  auto& source = *std::get<Source*>(found);
  if (!source.device) {
    return graph::Refusal{.code = "no_device",
                          .message = std::format("source '{}' has no device", source.id),
                          .field = "id"};
  }

  const Json previous = write_device(*source.device);
  source.device.reset();
  return Applied{
      .log = {{"change", "unlink_device"}, {"source", source.id}, {"previous", previous}}};
}

RunningProject::ApplyResult RunningProject::apply(const RenameNode& change) {
  auto found = find_node(change.id);
  if (auto* refusal = std::get_if<graph::Refusal>(&found)) {
    return std::move(*refusal);
  }
  return std::visit(
      [&](auto* node) {
        const std::string previous = std::exchange(node->name, change.name);
        return Applied{.log = {{"change", "rename_node"},
                               {kind_of(*node), node->id},
                               {"previous", previous},
                               {"value", node->name}}};
      },
      std::get<FoundNode>(found).node);
}

RunningProject::ApplyResult RunningProject::apply(const RemoveNode& change) {
  auto found = find_node(change.id);
  if (auto* refusal = std::get_if<graph::Refusal>(&found)) {
    return std::move(*refusal);
  }
  const auto& [found_space, found_node] = std::get<FoundNode>(found);
  auto& space = *found_space;
  if (auto refusal = edit(schedulers_.at(space.id),
                          [&](graph::Graph& graph) { return graph.remove(change.id); })) {
    return *std::move(refusal);
  }

  const std::string kind = std::visit([](auto* node) { return kind_of(*node); }, found_node);
  Json previous = {{kind, std::visit([](auto* node) { return write_node(*node); }, found_node)},
                   {"connections", Json::array()}};
  std::erase_if(space.connections, [&](const Connection& connection) {
    const bool connected = connection.from == change.id || connection.to == change.id;
    if (connected) {
      previous["connections"].push_back(write_connection(connection));
    }
    return connected;
  });
  // an identifier is unique, so only one of the two lists has it
  std::erase_if(space.operators, [&](const Operator& op) { return op.id == change.id; });
  std::erase_if(space.sources, [&](const Source& source) { return source.id == change.id; });
  return Applied{.log = {{"change", "remove_node"}, {kind, change.id}, {"previous", previous}}};
}

RunningProject::ApplyResult RunningProject::apply(const MoveNode& change) {
  auto found = find_node(change.id);
  if (auto* refusal = std::get_if<graph::Refusal>(&found)) {
    return std::move(*refusal);
  }
  return std::visit(
      [&](auto* node) {
        const auto previous = std::exchange(node->canvas, change.canvas);
        return Applied{.log = {{"change", "move_node"},
                               {kind_of(*node), node->id},
                               {"previous", write_canvas(previous)},
                               {"value", write_canvas(node->canvas)}}};
      },
      std::get<FoundNode>(found).node);
}

RunningProject::ApplyResult RunningProject::apply(const Connect& change) {
  // a connection always goes to an operator, and never to a source
  auto found = find_operator(change.connection.to, "to");
  if (auto* refusal = std::get_if<graph::Refusal>(&found)) {
    return std::move(*refusal);
  }
  auto& space = *std::get<FoundOperator>(found).space;
  if (auto refusal = edit(schedulers_.at(space.id),
                          [&](graph::Graph& graph) { return connect(graph, change.connection); })) {
    return *std::move(refusal);
  }

  space.connections.push_back(change.connection);
  return Applied{.log = {{"change", "connect"}, {"value", write_connection(change.connection)}}};
}

RunningProject::ApplyResult RunningProject::apply(const Disconnect& change) {
  auto found = find_operator(change.connection.to, "to");
  if (auto* refusal = std::get_if<graph::Refusal>(&found)) {
    return std::move(*refusal);
  }
  auto& space = *std::get<FoundOperator>(found).space;

  Json previous;
  auto refusal =
      edit(schedulers_.at(space.id), [&](graph::Graph& graph) -> std::optional<graph::Refusal> {
        auto result = fill_ports(graph, change.connection);
        if (auto* incomplete = std::get_if<graph::Refusal>(&result)) {
          return std::move(*incomplete);
        }
        const auto& removed = std::get<graph::Connection>(result);
        if (auto refused = graph.disconnect(removed)) {
          return refused;
        }
        // the names can be left out in the command, in the project, or in both
        const auto stored = std::ranges::find_if(space.connections, [&](const Connection& saved) {
          const auto completed = fill_ports(graph, saved);
          const auto* connection = std::get_if<graph::Connection>(&completed);
          return connection != nullptr && *connection == removed;
        });
        if (stored != space.connections.end()) {
          previous = write_connection(*stored);
          space.connections.erase(stored);
        }
        return std::nullopt;
      });
  if (refusal) {
    return *std::move(refusal);
  }
  return Applied{.log = {{"change", "disconnect"}, {"previous", previous}}};
}

RunningProject::ApplyResult RunningProject::apply(const ChangeSettings& change) {
  auto found = find_node(change.id);
  if (auto* refusal = std::get_if<graph::Refusal>(&found)) {
    return std::move(*refusal);
  }
  const auto& [space, found_node] = std::get<FoundNode>(found);
  auto& scheduler = schedulers_.at(space->id);
  auto result = std::visit(
      [&](auto* node) -> ApplyResult {
        const auto descriptions = settings_of(*node);
        if (auto refusal = graph::check_settings(descriptions, change.settings)) {
          return *std::move(refusal);
        }

        // merge only adds the settings that are missing
        graph::Settings previous = node->settings;
        previous.merge(graph::default_settings(descriptions));
        graph::Settings settings = change.settings;
        settings.insert(previous.begin(), previous.end());
        // does nothing for a source, because nothing runs for it in the graph
        scheduler.change_settings(node->id, settings);
        node->settings = std::move(settings);

        std::erase_if(previous, [&](const auto& setting) {
          return !change.settings.contains(setting.first);
        });
        return Applied{.log = {{"change", "change_settings"},
                               {kind_of(*node), node->id},
                               {"previous", write_settings(previous)},
                               {"value", write_settings(change.settings)}}};
      },
      found_node);

  const auto* const* source = std::get_if<Source*>(&found_node);
  if (std::holds_alternative<Applied>(result) && source != nullptr && (*source)->device) {
    const auto& device = *(*source)->device;
    connected_devices_.send_settings({.program = device.program, .key = device.key},
                                     change.settings);
  }
  return result;
}

RunningProject::ApplyResult RunningProject::apply(const RenameProject& change) {
  const std::string previous = std::exchange(project_.name, change.name);
  return Applied{
      .log = {{"change", "rename_project"}, {"previous", previous}, {"value", project_.name}}};
}

}  // namespace stilltracking::project
