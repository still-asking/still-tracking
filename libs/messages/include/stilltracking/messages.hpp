// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace stilltracking::messages {

struct Envelope {
  std::uint32_t stream;
  std::uint32_t sequence;
  std::int64_t time;
};

constexpr std::size_t envelope_size = 16;

std::array<std::uint8_t, envelope_size> write_envelope(const Envelope& envelope);

std::optional<Envelope> read_envelope(std::span<const std::uint8_t> message);

}  // namespace stilltracking::messages
