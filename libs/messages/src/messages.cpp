// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "stilltracking/messages.hpp"

#include <detections_generated.h>
#include <flatbuffers/buffer.h>
#include <flatbuffers/flatbuffer_builder.h>
#include <targets_generated.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace stilltracking::messages {

namespace {

std::vector<std::uint8_t> assemble(const Envelope& envelope,
                                   const flatbuffers::FlatBufferBuilder& builder) {
  std::array<std::uint8_t, envelope_size> envelope_bytes = write_envelope(envelope);

  std::vector<std::uint8_t> message =
      std::vector<std::uint8_t>(envelope_bytes.begin(), envelope_bytes.end());

  auto message_contents = std::span(builder.GetBufferPointer(), builder.GetSize());
  message.insert(message.end(), message_contents.begin(), message_contents.end());

  return message;
}

}  // namespace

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

std::vector<std::uint8_t> build_detections(const Envelope& envelope, const DetectionsData& data) {
  // create a flatbuffer builder
  flatbuffers::FlatBufferBuilder builder;
  std::vector<flatbuffers::Offset<Detection>> offsets;

  // loop over the detections and add them to the offsets
  for (const auto& detection : data.detections) {
    offsets.push_back(CreateDetection(builder, &detection.position, &detection.covariance));
  }

  // write the outer table and close the message
  builder.Finish(CreateDetectionsDirect(builder, data.source.c_str(),
                                        data.coordinate_system.c_str(), &offsets));

  // return the message with the envelope
  return assemble(envelope, builder);
}

std::vector<std::uint8_t> build_targets(const Envelope& envelope, const TargetsData& data) {
  // create a flatbuffer builder
  flatbuffers::FlatBufferBuilder builder;
  std::vector<flatbuffers::Offset<Target>> offsets;

  // loop over the targets and add them to the offsets
  for (const auto& target : data.targets) {
    offsets.push_back(CreateTargetDirect(builder, target.id.c_str(), target.slot, &target.position,
                                         &target.velocity, target.confidence));
  }

  // write the outer table and close the message
  builder.Finish(CreateTargetsDirect(builder, data.operator_id.c_str(),
                                     data.coordinate_system.c_str(), &offsets));

  // return the message with the envelope
  return assemble(envelope, builder);
}

}  // namespace stilltracking::messages
