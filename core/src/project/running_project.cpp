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
#include "project/create.hpp"

namespace stilltracking::project {

namespace {

std::optional<graph::Refusal> edit(
    graph::LiveScheduler& scheduler,
    const std::function<std::optional<graph::Refusal>(graph::Graph&)>& change) {
  std::optional<graph::Refusal> refusal;
  scheduler.edit([&](graph::Graph& graph) { refusal = change(graph); });
  return refusal;
}

}  // namespace

RunningProject::RunningProject(Project project, Graphs graphs) : project_(std::move(project)) {
  for (auto& [space, built] : graphs) {
    schedulers_[space].edit([&](graph::Graph& graph) { graph = std::move(built); });
  }
}

std::variant<Answer, graph::Refusal> RunningProject::execute(const Command& command) {
  const std::scoped_lock lock(mutex_);
  auto applied = std::visit([&](const auto& change) { return apply(change); }, command.change);
  if (auto* refusal = std::get_if<graph::Refusal>(&applied)) {
    return std::move(*refusal);
  }
  ++project_.revision;
  return Answer{.revision = project_.revision,
                .created_id = std::get<std::string>(std::move(applied))};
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

RunningProject::Applied RunningProject::apply(const AddOperator& change) {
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
  return op.id;
}

RunningProject::Applied RunningProject::apply(const RenameOperator& change) {
  auto found = find_operator(change.id, "id");
  if (auto* refusal = std::get_if<graph::Refusal>(&found)) {
    return std::move(*refusal);
  }
  std::get<FoundOperator>(found).op->name = change.name;
  return {};
}

RunningProject::Applied RunningProject::apply(const RemoveOperator& change) {
  auto found = find_operator(change.id, "id");
  if (auto* refusal = std::get_if<graph::Refusal>(&found)) {
    return std::move(*refusal);
  }
  auto& space = *std::get<FoundOperator>(found).space;
  if (auto refusal = edit(schedulers_.at(space.id),
                          [&](graph::Graph& graph) { return graph.remove(change.id); })) {
    return *std::move(refusal);
  }

  std::erase_if(space.operators, [&](const Operator& op) { return op.id == change.id; });
  std::erase_if(space.connections, [&](const Connection& connection) {
    return connection.from == change.id || connection.to == change.id;
  });
  return {};
}

RunningProject::Applied RunningProject::apply(const Connect& change) {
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
  return {};
}

RunningProject::Applied RunningProject::apply(const Disconnect& change) {
  auto found = find_operator(change.connection.to, "to");
  if (auto* refusal = std::get_if<graph::Refusal>(&found)) {
    return std::move(*refusal);
  }
  auto& space = *std::get<FoundOperator>(found).space;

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
        std::erase_if(space.connections, [&](const Connection& saved) {
          const auto completed = fill_ports(graph, saved);
          const auto* connection = std::get_if<graph::Connection>(&completed);
          return connection != nullptr && *connection == removed;
        });
        return std::nullopt;
      });
  if (refusal) {
    return *std::move(refusal);
  }
  return {};
}

RunningProject::Applied RunningProject::apply(const ChangeSettings& change) {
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
  graph::Settings settings = change.settings;
  settings.merge(op->settings);
  settings.merge(graph::default_settings(descriptions));
  schedulers_.at(space->id).change_settings(op->id, settings);
  op->settings = std::move(settings);
  return {};
}

RunningProject::Applied RunningProject::apply(const RenameProject& change) {
  project_.name = change.name;
  return {};
}

RunningProject::Applied RunningProject::apply(const MoveBox& change) {
  auto* canvas = find_canvas(change.id);
  if (canvas == nullptr) {
    return graph::Refusal{
        .code = "unknown_operator",
        .message = std::format("operator or source '{}' could not be found", change.id),
        .field = "id"};
  }
  *canvas = change.canvas;
  return {};
}

}  // namespace stilltracking::project
