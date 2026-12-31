// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <stilltracking/setting.hpp>

#include "graph/refusal.hpp"

// shared with the drivers, in libs/common
namespace stilltracking::graph {

using stilltracking::check_settings;
using stilltracking::default_settings;
using stilltracking::SettingDescription;
using stilltracking::Settings;
using stilltracking::SettingType;
using stilltracking::SettingValue;

}  // namespace stilltracking::graph
