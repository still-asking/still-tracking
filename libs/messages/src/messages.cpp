// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "stilltracking/messages.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <optional>

#include "detections_generated.h"
#include "targets_generated.h"

namespace stilltracking::messages {

static_assert(sizeof(Envelope) == envelope_size);
static_assert(std::endian::native == std::endian::little);

std::array<std::uint8_t, envelope_size> write_envelope(const Envelope& envelope) {
  return std::bit_cast<std::array<std::uint8_t, envelope_size>>(envelope);
}

std::optional<Envelope> read_envelope(std::span<const std::uint8_t> message) {
  // if the size of the message is smaller then the size of the envelope, there is no envelope
  if (message.size() < envelope_size) {
    return std::nullopt;
  }

  // we copy the first 16 bytes (size of the envelope) of the message into an array
  std::array<std::uint8_t, envelope_size> first_bytes{};
  std::copy_n(message.begin(), envelope_size, first_bytes.begin());

  // we return the envelope
  return std::bit_cast<Envelope>(first_bytes);
}

}  // namespace stilltracking::messages
