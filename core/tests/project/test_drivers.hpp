// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <stilltracking/driver_description.hpp>

#include "graph/setting.hpp"
#include "project/source.hpp"

// one driver with one model, which sends detections and has two settings
inline stilltracking::project::Drivers test_drivers() {
  using stilltracking::graph::SettingType;
  const stilltracking::driver::ModelDescription model{
      .key = "sim-detector",
      .name = "Simulated detector",
      .requirements = {},
      .streams = {{.key = "detections", .type = "detections", .level = "detections"}},
      .settings = {{.name = "speed", .type = SettingType::number, .default_value = 0.0},
                   {.name = "rate", .type = SettingType::number, .default_value = 1.0}}};
  return {{"driver-sim", {.program = "driver-sim", .name = "Simulated driver", .models = {model}}}};
}
