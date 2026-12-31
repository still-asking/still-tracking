// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <filesystem>
#include <optional>
#include <variant>

#include "graph/refusal.hpp"
#include "project/project.hpp"

namespace stilltracking::project {

std::variant<Project, graph::Refusal> load(const std::filesystem::path& path);

std::optional<graph::Refusal> save(const Project& project, const std::filesystem::path& path);

}  // namespace stilltracking::project
