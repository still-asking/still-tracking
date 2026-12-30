// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "graph/graph.hpp"

#include <algorithm>
#include <format>
#include <utility>

namespace stilltracking::graph {

namespace {

const Port* find_port(const std::vector<Port>& ports, const std::string& name) {
  const auto found = std::ranges::find(ports, name, &Port::name);
  return found == ports.end() ? nullptr : &*found;
}

Refusal unknown_operator(const std::string& id, const std::string& field) {
  return Refusal{.code = "unknown_operator",
                 .message = std::format("operator '{}' could not be found", id),
                 .field = field};
}

}  // namespace

std::set<std::string> Graph::downstream_of(const std::string& id) const {
  std::set<std::string> reached;
  std::vector<std::string> to_visit = {id};

  while (!to_visit.empty()) {
    const std::string current = to_visit.back();
    to_visit.pop_back();

    for (const auto& connection : connections_) {
      // insert says whether the operator is new, so each one is visited only once
      if (connection.from == current && reached.insert(connection.to).second) {
        to_visit.push_back(connection.to);
      }
    }
  }
  return reached;
}

std::optional<Refusal> Graph::add(const std::string& id, Node node) {
  if (!nodes_.try_emplace(id, std::move(node)).second) {
    return Refusal{.code = "already_exists",
                   .message = std::format("operator '{}' already exists", id),
                   .field = "id"};
  }
  return std::nullopt;
}

std::optional<Refusal> Graph::remove(const std::string& id) {
  if (nodes_.erase(id) == 0) {
    return unknown_operator(id, "id");
  }
  std::erase_if(connections_, [&id](const Connection& connection) {
    return connection.from == id || connection.to == id;
  });
  return std::nullopt;
}

std::optional<Refusal> Graph::connect(const Connection& connection) {
  // both operators exist
  const auto from = nodes_.find(connection.from);
  if (from == nodes_.end()) {
    return unknown_operator(connection.from, "from");
  }
  const auto to = nodes_.find(connection.to);
  if (to == nodes_.end()) {
    return unknown_operator(connection.to, "to");
  }

  // both ports exist, with the same type
  const Port* output = find_port(from->second.description.outputs, connection.output);
  if (output == nullptr) {
    return Refusal{.code = "unknown_output",
                   .message = std::format("operator '{}' has no output '{}'", connection.from,
                                          connection.output),
                   .field = "output"};
  }
  const Port* input = find_port(to->second.description.inputs, connection.input);
  if (input == nullptr) {
    return Refusal{
        .code = "unknown_input",
        .message = std::format("operator '{}' has no input '{}'", connection.to, connection.input),
        .field = "input"};
  }
  if (output->type != input->type) {
    return Refusal{.code = "type_mismatch",
                   .message = "the output and the input have different types",
                   .field = "input"};
  }

  // the connection is new and closes no loop
  if (std::ranges::find(connections_, connection) != connections_.end()) {
    return Refusal{
        .code = "already_connected", .message = "this connection already exists", .field = ""};
  }
  if (connection.from == connection.to || downstream_of(connection.to).contains(connection.from)) {
    return Refusal{.code = "loop", .message = "this connection would close a loop", .field = ""};
  }

  connections_.push_back(connection);
  return std::nullopt;
}

std::optional<Refusal> Graph::disconnect(const Connection& connection) {
  if (std::erase(connections_, connection) == 0) {
    return Refusal{
        .code = "unknown_connection", .message = "this connection does not exist", .field = ""};
  }
  return std::nullopt;
}

}  // namespace stilltracking::graph
