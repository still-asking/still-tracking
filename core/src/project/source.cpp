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

const driver::ModelDescription* find_model(const Drivers& drivers, const DeviceModel& model) {
  const auto driver = drivers.find(model.program);
  if (driver == drivers.end()) {
    return nullptr;
  }
  const auto& models = driver->second.models;
  const auto found = std::ranges::find(models, model.key, &driver::ModelDescription::key);
  return found == models.end() ? nullptr : &*found;
}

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
  const auto* model = find_model(drivers, source.model);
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
  if (auto refusal = graph::check_settings(model->settings, source.settings)) {
    refusal->field = "settings/" + refusal->field;
    return refusal;
  }
  return source.pose ? check_pose(*source.pose) : std::nullopt;
}

std::optional<graph::Refusal> check_sources(const Project& project, const Drivers& drivers) {
  for (std::size_t i = 0; i < project.spaces.size(); ++i) {
    const auto& sources = project.spaces.at(i).sources;
    for (std::size_t j = 0; j < sources.size(); ++j) {
      if (auto refusal = check_source(sources.at(j), drivers)) {
        refusal->field = std::format("/spaces/{}/sources/{}/{}", i, j, refusal->field);
        return refusal;
      }
    }
  }
  return std::nullopt;
}

}  // namespace stilltracking::project
