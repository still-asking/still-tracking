// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <stilltracking/driver_description.hpp>

#include "project/source.hpp"

// one driver with four models. the first two send detections, then one sends targets, and the last
// one sends both
inline stilltracking::project::Drivers test_drivers() {
  using stilltracking::graph::SettingType;
  const stilltracking::driver::ModelDescription detector{
      .key = "sim-detector",
      .name = "Simulated detector",
      .requirements = {},
      .streams = {{.key = "detections", .type = "detections", .level = "detections"}},
      .settings = {{.name = "speed", .type = SettingType::number, .default_value = 0.0},
                   {.name = "rate", .type = SettingType::number, .default_value = 1.0}}};
  // the default rate of the first model is too high for this one
  const stilltracking::driver::ModelDescription slow_detector{
      .key = "slow-detector",
      .name = "Slow detector",
      .requirements = {},
      .streams = detector.streams,
      .settings = {{.name = "speed", .type = SettingType::number, .default_value = 1.0},
                   {.name = "rate", .type = SettingType::number, .max = 0.0, .default_value = 0.0},
                   {.name = "size", .type = SettingType::number, .default_value = 1.0}}};
  const stilltracking::driver::ModelDescription tracker{
      .key = "sim-tracker",
      .name = "Simulated tracker",
      .requirements = {},
      .streams = {{.key = "targets", .type = "targets", .level = "targets"}},
      .settings = {}};
  const stilltracking::driver::ModelDescription both{
      .key = "sim-both",
      .name = "Simulated detector and tracker",
      .requirements = {},
      .streams = {detector.streams.front(), tracker.streams.front()},
      .settings = {}};
  return {{"driver-sim",
           {.program = "driver-sim",
            .name = "Simulated driver",
            .models = {detector, slow_detector, tracker, both}}}};
}
