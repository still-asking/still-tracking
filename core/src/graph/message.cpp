// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "graph/message.hpp"

#include <stilltracking/messages.hpp>
#include <variant>

namespace stilltracking::graph {

namespace {

graph::DataType type_of_content(const messages::DetectionsData&) {
  return graph::DataType::detections;
}

graph::DataType type_of_content(const messages::TargetsData&) {
  return graph::DataType::targets;
}

}  // namespace

graph::DataType type_of(const graph::Data& data) {
  return std::visit([](const auto& content) { return type_of_content(content); }, data);
}

}  // namespace stilltracking::graph
