// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "project/source.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>

#include "graph/setting.hpp"
#include "project/project_json.hpp"

namespace stilltracking::project {

std::optional<graph::Refusal> check_pose(const Pose& pose) {
  double sum = 0;
  for (const double value : pose.rotation) {
    sum += value * value;
  }
  constexpr double tolerance = 0.001;
  // written this way, a value that is not a number is refused too
  if (!(std::abs(std::sqrt(sum) - 1) <= tolerance)) {
    return graph::Refusal{.code = "invalid_rotation",
                          .message = "the rotation must be a quaternion of length 1",
                          .field = "pose/rotation"};
  }
  return std::nullopt;
}

std::optional<graph::Refusal> check_source(const Source& source, const Drivers& drivers) {
  if (!drivers.contains(source.model.program)) {
    return graph::Refusal{
        .code = "unknown_driver",
        .message = std::format("driver '{}' has no description file", source.model.program),
        .field = "model/program"};
  }
  const auto* model = driver::find_model(drivers, source.model);
  if (model == nullptr) {
    return graph::Refusal{.code = "unknown_model",
                          .message = std::format("driver '{}' has no model '{}'",
                                                 source.model.program, source.model.key),
                          .field = "model/key"};
  }
  const auto type = data_type_name(source.type);
  if (std::ranges::find(model->streams, type, &driver::StreamDescription::type) ==
      model->streams.end()) {
    return graph::Refusal{
        .code = "unknown_stream",
        .message = std::format("model '{}' has no stream of type '{}'", source.model.key, type),
        .field = "type"};
  }
  if (source.device && std::ranges::none_of(model->streams, [&](const auto& stream) {
        return stream.key == source.device->stream && stream.type == type;
      })) {
    return graph::Refusal{.code = "unknown_stream",
                          .message = std::format("model '{}' has no stream '{}' of type '{}'",
                                                 source.model.key, source.device->stream, type),
                          .field = "device/stream"};
  }
  if (auto refusal = graph::check_settings(model->settings, source.settings)) {
    refusal->field = "settings/" + refusal->field;
    return refusal;
  }
  return source.pose ? check_pose(*source.pose) : std::nullopt;
}

std::optional<graph::Refusal> check_stream_is_free(const Source& source, const Project& project) {
  if (!source.device) {
    return std::nullopt;
  }
  for (const auto& space : project.spaces) {
    for (const auto& other : space.sources) {
      if (other.id != source.id && other.device == source.device) {
        return graph::Refusal{
            .code = "stream_already_used",
            .message = std::format("stream '{}' of device '{}' already feeds source '{}'",
                                   source.device->stream, source.device->key, other.id),
            .field = "device/stream"};
      }
    }
  }
  return std::nullopt;
}

std::optional<graph::Refusal> check_sources(const Project& project, const Drivers& drivers) {
  for (std::size_t i = 0; i < project.spaces.size(); ++i) {
    const auto& sources = project.spaces.at(i).sources;
    for (std::size_t j = 0; j < sources.size(); ++j) {
      auto refusal = check_source(sources.at(j), drivers);
      if (!refusal) {
        refusal = check_stream_is_free(sources.at(j), project);
      }
      if (refusal) {
        refusal->field = std::format("/spaces/{}/sources/{}/{}", i, j, refusal->field);
        return refusal;
      }
    }
  }
  return std::nullopt;
}

}  // namespace stilltracking::project
