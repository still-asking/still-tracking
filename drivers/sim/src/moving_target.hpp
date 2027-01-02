// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <array>
#include <chrono>
#include <random>
#include <stilltracking/messages.hpp>

namespace stilltracking::drivers::sim {

enum class Path { circle, line };

constexpr double default_noise = 0.02;  // m

struct TargetSettings {
  Path path = Path::circle;
  double size = 2;               // m
  double speed = 1;              // m.s^-1
  double noise = default_noise;  // m
};

using Position = std::array<double, 3>;

class MovingTarget {
 private:
  double progress_ = 0;

 public:
  void advance(std::chrono::duration<double> elapsed, const TargetSettings& settings);
  Position position(const TargetSettings& settings) const;
};

messages::DetectionData measure(const Position& position, double noise, std::mt19937_64& random);

}  // namespace stilltracking::drivers::sim
