// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <map>
#include <optional>
#include <stilltracking/driver_description.hpp>
#include <string>

#include "graph/refusal.hpp"
#include "project/project.hpp"

namespace stilltracking::project {

using Drivers = std::map<std::string, driver::DriverDescription>;

const driver::ModelDescription* find_model(const Drivers& drivers, const DeviceModel& model);

std::optional<graph::Refusal> check_pose(const Pose& pose);

std::optional<graph::Refusal> check_source(const Source& source, const Drivers& drivers);

std::optional<graph::Refusal> check_sources(const Project& project, const Drivers& drivers);

}  // namespace stilltracking::project
