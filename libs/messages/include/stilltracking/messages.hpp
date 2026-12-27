// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <flatbuffers/buffer.h>
#include <flatbuffers/verifier.h>
#include <types_generated.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "detections_generated.h"
#include "targets_generated.h"

namespace stilltracking::messages {

struct Envelope {
  std::uint32_t stream;
  std::uint32_t sequence;
  std::int64_t time;
};

struct DetectionData {
  Vec3 position;
  Covariance covariance;
};

struct DetectionsData {
  std::string source;
  std::string coordinate_system;
  std::vector<DetectionData> detections;
};

struct TargetData {
  std::string id;
  std::uint32_t slot = 0;
  Vec3 position;
  Vec3 velocity;
  float confidence = 0;
};

struct TargetsData {
  std::string operator_id;
  std::string coordinate_system;
  std::vector<TargetData> targets;
};

constexpr std::size_t envelope_size = 16;

std::array<std::uint8_t, envelope_size> write_envelope(const Envelope& envelope);
std::optional<Envelope> read_envelope(std::span<const std::uint8_t> message);

std::vector<std::uint8_t> build_detections(const Envelope& envelope, const DetectionsData& data);
std::vector<std::uint8_t> build_targets(const Envelope& envelope, const TargetsData& data);

// the pointer returned here points into message, so these bytes have to stay alive while we use the
// pointer
template <typename Table>
const Table* read_content(std::span<const std::uint8_t> message) {
  // if the message is shorter than envelope size, it is not valid and we return nullptr
  if (message.size() < envelope_size) {
    return nullptr;
  }

  // we get the contents of the message without the envelope
  const auto content = message.subspan(envelope_size);

  // now we verify
  flatbuffers::Verifier verifier(content.data(), content.size());
  if (!verifier.VerifyBuffer<Table>()) {
    return nullptr;
  }
  return flatbuffers::GetRoot<Table>(content.data());
}

}  // namespace stilltracking::messages
