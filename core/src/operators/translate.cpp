// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception
//

#include <operators/translate.hpp>

namespace stilltracking::operators {

graph::OperatorDescription Translate::description() {
  return graph::OperatorDescription{
      .type = "translate",
      .inputs = {graph::Port{.name = "detections", .type = graph::DataType::detections}},
      .outputs = {graph::Port{.name = "detections", .type = graph::DataType::detections}},
      .settings = {
          graph::SettingDescription{
              .name = "x", .type = graph::SettingType::number, .unit = "m", .default_value = 0.0},
          graph::SettingDescription{
              .name = "y", .type = graph::SettingType::number, .unit = "m", .default_value = 0.0},
          graph::SettingDescription{
              .name = "z", .type = graph::SettingType::number, .unit = "m", .default_value = 0.0}}};
}

void Translate::on_settings(const graph::Settings& settings) {
  x_ = std::get<double>(settings.at("x"));
  y_ = std::get<double>(settings.at("y"));
  z_ = std::get<double>(settings.at("z"));
}

std::vector<graph::Result> Translate::on_data(std::string_view /*input*/,
                                              const graph::MessagePtr& message) {
  auto translated = *message;
  auto& detections = std::get<messages::DetectionsData>(translated.data).detections;

  for (auto& detection : detections) {
    detection.position = messages::Vec3{detection.position.x() + static_cast<float>(x_),
                                        detection.position.y() + static_cast<float>(y_),
                                        detection.position.z() + static_cast<float>(z_)};
  }

  return {graph::Result{.output = "detections",
                        .message = std::make_shared<const graph::Message>(std::move(translated))}};
}
}  // namespace stilltracking::operators
