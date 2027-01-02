// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <stilltracking/messages.hpp>

#include "project/project.hpp"

namespace stilltracking::project {

// from the coordinates of a device to those of its space
messages::DetectionData to_space(const messages::DetectionData& detection, const Pose& pose);

}  // namespace stilltracking::project
