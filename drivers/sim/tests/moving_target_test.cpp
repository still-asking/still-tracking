// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "moving_target.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <chrono>
#include <cmath>
#include <numbers>
#include <random>

namespace sim = stilltracking::drivers::sim;

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using Seconds = std::chrono::duration<double>;

namespace {
constexpr double tolerance = 1e-9;
}

TEST_CASE("target stays on the circle and is back at the start after one turn") {
  const sim::TargetSettings settings{.path = sim::Path::circle, .size = 4, .speed = 1};
  constexpr double radius = 2;
  constexpr int steps = 100;
  const Seconds one_turn{2 * std::numbers::pi * radius};

  sim::MovingTarget target;
  const auto start = target.position(settings);
  for (int i = 0; i < steps; ++i) {
    target.advance(one_turn / steps, settings);
    const auto [x, y, z] = target.position(settings);
    CHECK_THAT(std::hypot(x, y), WithinAbs(radius, tolerance));
    CHECK(z == 0);
  }

  const auto end = target.position(settings);
  CHECK_THAT(end[0], WithinAbs(start[0], tolerance));
  CHECK_THAT(end[1], WithinAbs(start[1], tolerance));
}

TEST_CASE("target turns back at each end of the line") {
  const sim::TargetSettings settings{.path = sim::Path::line, .size = 2, .speed = 1};
  sim::MovingTarget target;

  // the line goes from -1 to 1, at 1 metre per second
  for (const double expected : {-1, 0, 1, 0, -1, 0, 1}) {
    const auto [x, y, z] = target.position(settings);
    CHECK_THAT(x, WithinAbs(expected, tolerance));
    CHECK(y == 0);
    CHECK(z == 0);
    target.advance(Seconds(1), settings);
  }
}

TEST_CASE("target continues from where it was after a change of speed") {
  constexpr double size = 10;
  sim::TargetSettings settings{.path = sim::Path::line, .size = size, .speed = 1};
  sim::MovingTarget target;
  target.advance(Seconds(3), settings);
  const double before = target.position(settings)[0];

  settings.speed = 2;
  CHECK(target.position(settings)[0] == before);
  target.advance(Seconds(1), settings);
  CHECK_THAT(target.position(settings)[0], WithinAbs(before + 2, tolerance));
}

TEST_CASE("spread of the detections and their covariance match the noise") {
  constexpr double noise = 0.1;
  constexpr int count = 20'000;
  constexpr double five_percent = 0.05;
  const sim::Position position{1, 2, 3};
  std::mt19937_64 random{std::random_device{}()};

  sim::Position sum_of_squares{};
  for (int i = 0; i < count; ++i) {
    const auto measured = sim::measure(position, noise, random).position;
    sum_of_squares[0] += std::pow(measured.x() - position[0], 2);
    sum_of_squares[1] += std::pow(measured.y() - position[1], 2);
    sum_of_squares[2] += std::pow(measured.z() - position[2], 2);
  }
  for (const double sum : sum_of_squares) {
    CHECK_THAT(std::sqrt(sum / count), WithinRel(noise, five_percent));
  }

  const auto covariance = sim::measure(position, noise, random).covariance;
  constexpr float variance = 0.01F;
  CHECK_THAT(covariance.xx(), WithinRel(variance));
  CHECK_THAT(covariance.yy(), WithinRel(variance));
  CHECK_THAT(covariance.zz(), WithinRel(variance));
  CHECK(covariance.xy() == 0);
  CHECK(covariance.xz() == 0);
  CHECK(covariance.yz() == 0);

  // never zero, even with no noise
  CHECK(sim::measure(position, 0, random).covariance.xx() > 0);
}
