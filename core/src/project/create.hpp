// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <string>

#include "project/project.hpp"

namespace stilltracking::project {

std::string create_identifier();

Project create_project();

}  // namespace stilltracking::project
