// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <stilltracking/json_reader.hpp>
#include <string>
#include <string_view>
#include <variant>

#include "graph/graph.hpp"
#include "graph/message.hpp"
#include "graph/setting.hpp"
#include "project/project.hpp"

namespace stilltracking::project {

std::variant<Project, graph::Refusal> read(std::string_view text);

std::string write(const Project& project);

using json::Json;

// the name of a type of data in the file
std::string_view data_type_name(graph::DataType type);

Json write_pose(const Pose& pose);
Json write_device(const DeviceLink& device);
Json write_source(const Source& source);
Json write_operator(const Operator& op);
Json write_connection(const Connection& connection);
Json write_settings(const graph::Settings& settings);
Json write_canvas(const CanvasPosition& canvas);

}  // namespace stilltracking::project
