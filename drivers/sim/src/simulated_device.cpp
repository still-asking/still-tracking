// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "simulated_device.hpp"

#include <format>
#include <stilltracking/messages.hpp>
#include <utility>
#include <variant>

namespace stilltracking::drivers::sim {

namespace {

using Seconds = std::chrono::duration<double>;

std::chrono::steady_clock::duration period_of(double rate) {
  return std::chrono::duration_cast<std::chrono::steady_clock::duration>(Seconds(1 / rate));
}

}  // namespace

SimulatedDevice::SimulatedDevice(std::string key, std::uint32_t stream, Time now)
    : key_(std::move(key)),
      stream_(stream),
      target_time_(now),
      next_detection_(now + period_of(rate_)),
      last_health_(now) {}

void SimulatedDevice::move_target(Time now) {
  target_.advance(now - target_time_, settings_);
  target_time_ = now;
}

bool SimulatedDevice::change(const std::string& name, const SettingValue& value) {
  if (name == "path") {
    const auto* path = std::get_if<std::string>(&value);
    if (path == nullptr || (*path != "circle" && *path != "line")) {
      return false;
    }
    settings_.path = *path == "circle" ? Path::circle : Path::line;
    return true;
  }

  const auto* number = std::get_if<double>(&value);
  if (number == nullptr || *number < 0) {
    return false;
  }
  if (name == "speed") {
    settings_.speed = *number;
    return true;
  }
  if (name == "noise") {
    settings_.noise = *number;
    return true;
  }
  if (name == "size" && *number > 0) {
    settings_.size = *number;
    return true;
  }
  if (name == "rate" && *number > 0) {
    rate_ = *number;
    return true;
  }
  return false;
}

driver::SettingsResult SimulatedDevice::apply(const driver::SettingsRequest& request, Time now) {
  move_target(now);  // with the previous settings
  driver::SettingsResult result{.request = request.request, .device = key_};
  for (const auto& [name, value] : request.values) {
    if (change(name, value)) {
      result.applied[name] = value;
    } else {
      result.rejected.push_back(
          {.name = name,
           .reason = "invalid_setting",
           .message = std::format("setting '{}' does not exist or cannot have this value", name)});
    }
  }
  next_detection_ = now + period_of(rate_);
  return result;
}

std::vector<std::uint8_t> SimulatedDevice::detect(Time now, std::mt19937_64& random) {
  move_target(now);
  const auto time = std::chrono::duration_cast<std::chrono::nanoseconds>(
      std::chrono::system_clock::now().time_since_epoch());

  // from the planned time, so that small delays do not lower the rate. after a long one, it starts
  // again from now instead of sending many at once
  const auto period = period_of(rate_);
  next_detection_ += period;
  if (next_detection_ < now) {
    next_detection_ = now + period;
  }

  ++sent_since_health_;
  return messages::build_detections(
      {.stream = stream_, .sequence = sequence_++, .time = time.count()},
      {.source = key_,
       .coordinate_system = key_,
       .detections = {measure(target_.position(settings_), settings_.noise, random)}});
}

driver::Health SimulatedDevice::health(Time now) {
  const double elapsed = Seconds(now - last_health_).count();
  const double rate = elapsed > 0 ? sent_since_health_ / elapsed : 0;
  last_health_ = now;
  sent_since_health_ = 0;
  return {.device = key_,
          .connection = driver::ConnectionState::connected,
          .streams = {{.key = "detections", .rate = rate, .lost = 0}}};
}

}  // namespace stilltracking::drivers::sim
