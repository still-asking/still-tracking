// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <variant>

#include "graph/graph.hpp"
#include "graph/setting.hpp"
#include "project/project.hpp"

namespace stilltracking::project {

std::variant<Project, graph::Refusal> read(std::string_view text);

std::string write(const Project& project);

// keeps the keys in the order they are written
using Json = nlohmann::ordered_json;

Json write_operator(const Operator& op);
Json write_connection(const Connection& connection);
Json write_settings(const graph::Settings& settings);
Json write_canvas(const CanvasPosition& canvas);

}  // namespace stilltracking::project
