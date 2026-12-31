// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "project/running_project.hpp"

#include <algorithm>
#include <format>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

#include "graph/graph.hpp"
#include "graph/setting.hpp"
#include "operators/registry.hpp"
#include "project/build.hpp"
#include "project/create.hpp"
#include "project/project_file.hpp"
#include "project/project_json.hpp"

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

}  // namespace

RunningProject::RunningProject(OpenedProject opened, std::function<void(const Project&)> on_change)
    : path_(std::move(opened.path)),
      problem_(std::move(opened.problem)),
      on_change_(std::move(on_change)),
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

CanvasPosition* RunningProject::find_canvas(const std::string& id) {
  for (auto& space : project_.spaces) {
    const auto op = std::ranges::find(space.operators, id, &Operator::id);
    if (op != space.operators.end()) {
      return &op->canvas;
    }
    const auto source = std::ranges::find(space.sources, id, &Source::id);
    if (source != space.sources.end()) {
      return &source->canvas;
    }
  }
  return nullptr;
}

RunningProject::ApplyResult RunningProject::apply(const AddOperator& change) {
  const auto space = std::ranges::find(project_.spaces, change.space, &Space::id);
  if (space == project_.spaces.end()) {
    return graph::Refusal{.code = "unknown_space",
                          .message = std::format("space '{}' could not be found", change.space),
                          .field = "space"};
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

RunningProject::ApplyResult RunningProject::apply(const RenameOperator& change) {
  auto found = find_operator(change.id, "id");
  if (auto* refusal = std::get_if<graph::Refusal>(&found)) {
    return std::move(*refusal);
  }
  auto& op = *std::get<FoundOperator>(found).op;
  const std::string previous = std::exchange(op.name, change.name);
  return Applied{.log = {{"change", "rename_operator"},
                         {"operator", op.id},
                         {"previous", previous},
                         {"value", op.name}}};
}

RunningProject::ApplyResult RunningProject::apply(const RemoveOperator& change) {
  auto found = find_operator(change.id, "id");
  if (auto* refusal = std::get_if<graph::Refusal>(&found)) {
    return std::move(*refusal);
  }
  const auto& [found_space, op] = std::get<FoundOperator>(found);
  auto& space = *found_space;
  if (auto refusal = edit(schedulers_.at(space.id),
                          [&](graph::Graph& graph) { return graph.remove(change.id); })) {
    return *std::move(refusal);
  }

  Json previous = {{"operator", write_operator(*op)}, {"connections", Json::array()}};
  std::erase_if(space.connections, [&](const Connection& connection) {
    const bool connected = connection.from == change.id || connection.to == change.id;
    if (connected) {
      previous["connections"].push_back(write_connection(connection));
    }
    return connected;
  });
  std::erase_if(space.operators, [&](const Operator& other) { return other.id == change.id; });
  return Applied{
      .log = {{"change", "remove_operator"}, {"operator", change.id}, {"previous", previous}}};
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
  auto found = find_operator(change.id, "id");
  if (auto* refusal = std::get_if<graph::Refusal>(&found)) {
    return std::move(*refusal);
  }
  const auto& [space, op] = std::get<FoundOperator>(found);
  const auto descriptions = operators::settings_of(op->type);
  if (auto refusal = graph::check_settings(descriptions, change.settings)) {
    return *std::move(refusal);
  }

  // merge only adds the settings that are missing
  graph::Settings previous = op->settings;
  previous.merge(graph::default_settings(descriptions));
  graph::Settings settings = change.settings;
  settings.insert(previous.begin(), previous.end());
  schedulers_.at(space->id).change_settings(op->id, settings);
  op->settings = std::move(settings);

  std::erase_if(previous,
                [&](const auto& setting) { return !change.settings.contains(setting.first); });
  return Applied{.log = {{"change", "change_settings"},
                         {"operator", op->id},
                         {"previous", write_settings(previous)},
                         {"value", write_settings(change.settings)}}};
}

RunningProject::ApplyResult RunningProject::apply(const RenameProject& change) {
  const std::string previous = std::exchange(project_.name, change.name);
  return Applied{
      .log = {{"change", "rename_project"}, {"previous", previous}, {"value", project_.name}}};
}

RunningProject::ApplyResult RunningProject::apply(const MoveBox& change) {
  auto* canvas = find_canvas(change.id);
  if (canvas == nullptr) {
    return graph::Refusal{
        .code = "unknown_operator",
        .message = std::format("operator or source '{}' could not be found", change.id),
        .field = "id"};
  }
  const auto previous = std::exchange(*canvas, change.canvas);
  return Applied{.log = {{"change", "move_box"},
                         {"box", change.id},
                         {"previous", write_canvas(previous)},
                         {"value", write_canvas(*canvas)}}};
}

}  // namespace stilltracking::project
