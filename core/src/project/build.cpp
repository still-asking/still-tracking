// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "project/build.hpp"

#include <cstddef>
#include <format>
#include <set>
#include <utility>
#include <vector>

#include "graph/message.hpp"
#include "graph/operator.hpp"
#include "graph/setting.hpp"
#include "operators/registry.hpp"

namespace stilltracking::project {

namespace {

struct Identifier {
  std::string id;
  std::string path;
};

template <typename T>
void add_identifiers(std::vector<Identifier>& identifiers, const std::vector<T>& objects,
                     const std::string& path) {
  for (std::size_t i = 0; i < objects.size(); ++i) {
    identifiers.push_back({.id = objects.at(i).id, .path = std::format("{}/{}/id", path, i)});
  }
}

std::vector<Identifier> identifiers_of(const Project& project) {
  std::vector<Identifier> identifiers = {{.id = project.id, .path = "/id"}};
  add_identifiers(identifiers, project.spaces, "/spaces");
  for (std::size_t i = 0; i < project.spaces.size(); ++i) {
    const auto& space = project.spaces.at(i);
    const std::string path = std::format("/spaces/{}", i);
    add_identifiers(identifiers, space.regions, path + "/regions");
    add_identifiers(identifiers, space.sources, path + "/sources");
    add_identifiers(identifiers, space.operators, path + "/operators");
  }
  return identifiers;
}

std::optional<graph::Refusal> check_identifiers(const Project& project) {
  std::set<std::string> known;
  for (const auto& [id, path] : identifiers_of(project)) {
    if (!known.insert(id).second) {
      return graph::Refusal{.code = "already_exists",
                            .message = std::format("identifier '{}' is used twice", id),
                            .field = path};
    }
  }
  return std::nullopt;
}

std::optional<graph::Refusal> add_source(graph::Graph& graph, const Source& source) {
  const std::string output = source.type == graph::DataType::targets ? "targets" : "detections";
  // a source has nothing to run: its data comes from a driver
  return graph.add(
      source.id,
      graph::Node{.description = {.type = "source",
                                  .outputs = {graph::Port{.name = output, .type = source.type}}},
                  .instance = nullptr});
}

std::optional<graph::Refusal> add_operator(graph::Graph& graph, const Operator& op) {
  auto result = create_node(op);
  if (auto* refusal = std::get_if<graph::Refusal>(&result)) {
    return std::move(*refusal);
  }
  return graph.add(op.id, std::get<graph::Node>(std::move(result)));
}

// side is "output" or "input"
std::optional<graph::Refusal> fill_port(std::string& name, const std::vector<graph::Port>& ports,
                                        const std::string& id, const std::string& side) {
  if (!name.empty()) {
    return std::nullopt;
  }
  if (ports.empty()) {
    return graph::Refusal{.code = "no_port",
                          .message = std::format("operator '{}' has no {}", id, side),
                          .field = side};
  }
  if (ports.size() > 1) {
    return graph::Refusal{
        .code = "missing_port_name",
        .message =
            std::format("operator '{}' has several {}s, so the connection must name one", id, side),
        .field = side};
  }
  name = ports.front().name;
  return std::nullopt;
}

graph::Refusal located(graph::Refusal refusal, const std::string& path) {
  refusal.field = refusal.field.empty() ? path : std::format("{}/{}", path, refusal.field);
  return refusal;
}

// adds every object of the list to the graph, and stops at the first refusal
template <typename T>
std::optional<graph::Refusal> add_all(graph::Graph& graph, const std::vector<T>& objects,
                                      const std::string& path,
                                      std::optional<graph::Refusal> (*add_one)(graph::Graph&,
                                                                               const T&)) {
  for (std::size_t i = 0; i < objects.size(); ++i) {
    if (auto refusal = add_one(graph, objects.at(i))) {
      return located(*std::move(refusal), std::format("{}/{}", path, i));
    }
  }
  return std::nullopt;
}

std::variant<graph::Graph, graph::Refusal> build_graph(const Space& space,
                                                       const std::string& path) {
  graph::Graph graph;
  if (auto refusal = add_all(graph, space.sources, path + "/sources", add_source)) {
    return *std::move(refusal);
  }
  if (auto refusal = add_all(graph, space.operators, path + "/operators", add_operator)) {
    return *std::move(refusal);
  }
  if (auto refusal = add_all(graph, space.connections, path + "/connections", connect)) {
    return *std::move(refusal);
  }
  return graph;
}

}  // namespace

std::variant<graph::Node, graph::Refusal> create_node(const Operator& op) {
  auto node = operators::create(op.type);
  if (!node) {
    return graph::Refusal{.code = "unknown_operator_type",
                          .message = std::format("operator type '{}' does not exist", op.type),
                          .field = "type"};
  }
  if (auto refusal = graph::check_settings(node->description.settings, op.settings)) {
    refusal->field = "settings/" + refusal->field;
    return *std::move(refusal);
  }

  graph::Settings settings = op.settings;
  // merge only adds the settings that are missing
  settings.merge(graph::default_settings(node->description.settings));
  node->instance->on_settings(settings);
  return *std::move(node);
}

std::variant<graph::Connection, graph::Refusal> fill_ports(const graph::Graph& graph,
                                                           const Connection& connection) {
  graph::Connection complete{.from = connection.from,
                             .output = connection.output,
                             .to = connection.to,
                             .input = connection.input};

  // the graph refuses an operator that does not exist
  const auto from = graph.nodes().find(connection.from);
  const auto to = graph.nodes().find(connection.to);
  if (from != graph.nodes().end() && to != graph.nodes().end()) {
    if (auto refusal =
            fill_port(complete.output, from->second.description.outputs, from->first, "output")) {
      return *std::move(refusal);
    }
    if (auto refusal =
            fill_port(complete.input, to->second.description.inputs, to->first, "input")) {
      return *std::move(refusal);
    }
  }
  return complete;
}

std::optional<graph::Refusal> connect(graph::Graph& graph, const Connection& connection) {
  auto result = fill_ports(graph, connection);
  if (auto* refusal = std::get_if<graph::Refusal>(&result)) {
    return std::move(*refusal);
  }
  return graph.connect(std::get<graph::Connection>(result));
}

std::variant<Graphs, graph::Refusal> build_graphs(const Project& project) {
  if (auto refusal = check_identifiers(project)) {
    return *std::move(refusal);
  }

  Graphs graphs;
  for (std::size_t i = 0; i < project.spaces.size(); ++i) {
    const auto& space = project.spaces.at(i);
    auto result = build_graph(space, std::format("/spaces/{}", i));
    if (auto* refusal = std::get_if<graph::Refusal>(&result)) {
      return std::move(*refusal);
    }
    graphs.emplace(space.id, std::get<graph::Graph>(std::move(result)));
  }
  return graphs;
}

}  // namespace stilltracking::project
