// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <span>
#include <stilltracking/messages.hpp>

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
