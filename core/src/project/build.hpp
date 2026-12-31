// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <map>
#include <optional>
#include <string>
#include <variant>

#include "graph/graph.hpp"
#include "graph/refusal.hpp"
#include "project/project.hpp"

namespace stilltracking::project {

using Graphs = std::map<std::string, graph::Graph>;

std::variant<Graphs, graph::Refusal> build_graphs(const Project& project);

// a source has nothing to run: its data comes from a driver
graph::Node create_source_node(const Source& source);

std::variant<graph::Node, graph::Refusal> create_node(const Operator& op);

std::variant<graph::Connection, graph::Refusal> fill_ports(const graph::Graph& graph,
                                                           const Connection& connection);

std::optional<graph::Refusal> connect(graph::Graph& graph, const Connection& connection);

}  // namespace stilltracking::project
