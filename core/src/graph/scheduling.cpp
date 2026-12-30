// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "graph/scheduling.hpp"

#include <algorithm>
#include <exception>
#include <format>
#include <iterator>
#include <stilltracking/log.hpp>

namespace stilltracking::graph {

namespace {

constexpr logging::Logger logger = logging::Logger{"graph"};
constexpr logging::Event operator_failed = logging::Event{"operator_failed"};
constexpr logging::Event unknown_output = logging::Event{"unknown_output"};

}  // namespace

void run_safely(const std::string& id, const std::function<void()>& action) {
  try {
    action();
  } catch (const std::exception& error) {
    logger.error(operator_failed, std::format("operator '{}' failed", id),
                 {{"operator", id}, {"error", error.what()}});
  }
}

std::vector<Connection> connections_from(const Graph& graph, const std::string& id,
                                         const Result& result) {
  const auto sender = graph.nodes().find(id);
  if (sender == graph.nodes().end()) {
    return {};
  }

  const auto& outputs = sender->second.description.outputs;
  if (std::ranges::find(outputs, result.output, &Port::name) == outputs.end()) {
    logger.error(unknown_output, std::format("operator '{}' has no output '{}'", id, result.output),
                 {{"operator", id}, {"output", result.output}});
    return {};
  }

  std::vector<Connection> connections;
  std::ranges::copy_if(graph.connections(), std::back_inserter(connections),
                       [&](const Connection& connection) {
                         return connection.from == id && connection.output == result.output;
                       });
  return connections;
}

}  // namespace stilltracking::graph
