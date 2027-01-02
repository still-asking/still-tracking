// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <filesystem>
#include <optional>

#include "graph/refusal.hpp"
#include "project/build.hpp"
#include "project/project.hpp"
#include "project/source.hpp"

namespace stilltracking::project {

struct OpenedProject {
  std::filesystem::path path;
  Project project = {};
  Graphs graphs = {};
  Drivers drivers = {};
  std::optional<graph::Refusal> problem = {};
};

OpenedProject open_project(const std::filesystem::path& path, Drivers drivers);

}  // namespace stilltracking::project
