// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <string>
#include <string_view>
#include <variant>

#include "graph/graph.hpp"
#include "project/project.hpp"

namespace stilltracking::project {

std::variant<Project, graph::Refusal> read(std::string_view text);

std::string write(const Project& project);

}  // namespace stilltracking::project
