// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <span>
#include <stilltracking/messages.hpp>
#include <vector>

namespace messages = stilltracking::messages;

namespace {
constexpr messages::Envelope test_envelope = messages::Envelope{1, 2, 3};
}

TEST_CASE("write an envelope and read back works") {
  std::array<std::uint8_t, messages::envelope_size> bytes = messages::write_envelope(test_envelope);

  CHECK(bytes[0] == 1);
  CHECK(bytes[4] == 2);
  CHECK(bytes[8] == 3);

  auto read_envelope = messages::read_envelope(bytes).value_or(messages::Envelope{});
  CHECK(read_envelope.stream == 1);
  CHECK(read_envelope.sequence == 2);
  CHECK(read_envelope.time == 3);
}

TEST_CASE("reading a message less than envelope_size returns empty result") {
  std::array<std::uint8_t, messages::envelope_size> bytes = messages::write_envelope(test_envelope);

  auto read_envelope = messages::read_envelope(std::span(bytes).first(messages::envelope_size - 1));
  CHECK(read_envelope == std::nullopt);
}

TEST_CASE("build a targets message and read it back") {
  const messages::TargetsData data{.operator_id = "operator-1",
                                   .coordinate_system = "space-1",
                                   .targets = {{.id = "target-1",
                                                .slot = 3,
                                                .position = {1, 2, 3},
                                                .velocity = {4, 5, 6},
                                                .confidence = 1}}};
  const std::vector<std::uint8_t> message = messages::build_targets(test_envelope, data);

  const auto* targets = messages::read_content<messages::Targets>(message);
  REQUIRE(targets != nullptr);
  CHECK(targets->operator_()->str() == "operator-1");
  CHECK(targets->coordinate_system()->str() == "space-1");
  REQUIRE(targets->targets()->size() == 1);

  const auto* target = targets->targets()->Get(0);
  CHECK(target->id()->str() == "target-1");
  CHECK(target->slot() == 3);
  CHECK(target->position()->y() == 2);
  CHECK(target->velocity()->z() == 6);
  CHECK(target->confidence() == 1);
}

TEST_CASE("a damaged message is refused") {
  const messages::DetectionsData data{
      .source = "source-1",
      .coordinate_system = "source-1",
      .detections = {{.position = {1, 2, 3}, .covariance = {1, 0, 0, 1, 0, 1}}}};
  const std::vector<std::uint8_t> message = messages::build_detections(test_envelope, data);

  CHECK(messages::read_content<messages::Detections>(message) != nullptr);
  const auto cut_message = std::span(message).first(message.size() - 1);
  CHECK(messages::read_content<messages::Detections>(cut_message) == nullptr);
}
