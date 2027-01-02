// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <chrono>
#include <cstdint>
#include <random>
#include <stilltracking/driver_messages.hpp>
#include <stilltracking/setting.hpp>
#include <string>
#include <vector>

#include "moving_target.hpp"

namespace stilltracking::drivers::sim {

constexpr double default_rate = 25;  // Hz

class SimulatedDevice {
 public:
  using Time = std::chrono::steady_clock::time_point;

 private:
  std::string key_;
  std::uint32_t stream_;
  TargetSettings settings_;
  double rate_ = default_rate;
  MovingTarget target_;
  Time target_time_;  // when the target was at its current position
  Time next_detection_;
  std::uint32_t sequence_ = 0;
  Time last_health_;
  std::uint32_t sent_since_health_ = 0;

  void move_target(Time now);
  bool change(const std::string& name, const SettingValue& value);

 public:
  SimulatedDevice(std::string key, std::uint32_t stream, Time now);

  const std::string& key() const {
    return key_;
  }
  Time next_detection() const {
    return next_detection_;
  }

  driver::SettingsResult apply(const driver::SettingsRequest& request, Time now);
  std::vector<std::uint8_t> detect(Time now, std::mt19937_64& random);
  driver::Health health(Time now);
};

}  // namespace stilltracking::drivers::sim
