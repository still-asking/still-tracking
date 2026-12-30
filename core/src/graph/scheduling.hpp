// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <functional>
#include <string>
#include <vector>

#include "graph/graph.hpp"

namespace stilltracking::graph {

// what both schedulers share

// runs the code of an operator. an error is logged, so that it does not stop the others
void run_safely(const std::string& id, const std::function<void()>& action);

// the connections that leave from this output. an unknown output is logged
std::vector<Connection> connections_from(const Graph& graph, const std::string& id,
                                         const Result& result);

}  // namespace stilltracking::graph
