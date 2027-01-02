// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "moving_target.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace stilltracking::drivers::sim {

namespace {

constexpr double smallest_error = 0.001;

double path_length(const TargetSettings& settings) {
  return settings.path == Path::circle ? std::numbers::pi * settings.size
                                       : settings.size + settings.size;
}

}  // namespace

void MovingTarget::advance(std::chrono::duration<double> elapsed, const TargetSettings& settings) {
  const double distance = settings.speed * elapsed.count();
  progress_ = std::fmod(progress_ + (distance / path_length(settings)), 1.0);
}

Position MovingTarget::position(const TargetSettings& settings) const {
  const double half = settings.size / 2;
  if (settings.path == Path::circle) {
    const double angle = 2 * std::numbers::pi * progress_;
    return {half * std::cos(angle), half * std::sin(angle), 0};
  }

  const double from_far_end = std::abs((2 * progress_) - 1);
  return {half - (settings.size * from_far_end), 0, 0};
}

messages::DetectionData measure(const Position& position, double noise, std::mt19937_64& random) {
  std::normal_distribution<double> error(0, 1);
  const auto with_error = [&](double value) {
    return static_cast<float>(value + (noise * error(random)));
  };
  const auto& [x, y, z] = position;

  const float measured_x = with_error(x);
  const float measured_y = with_error(y);
  const float measured_z = with_error(z);

  const double largest = std::max(noise, smallest_error);
  const auto variance = static_cast<float>(largest * largest);
  return {.position = messages::Vec3{measured_x, measured_y, measured_z},
          .covariance = messages::Covariance{variance, 0, 0, variance, 0, variance}};
}

}  // namespace stilltracking::drivers::sim
