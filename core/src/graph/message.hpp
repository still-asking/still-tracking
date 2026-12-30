// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <cstdint>
#include <memory>
#include <stilltracking/messages.hpp>
#include <string>
#include <variant>

namespace stilltracking::graph {

enum class DataType { detections, targets };

using Data = std::variant<messages::DetectionsData, messages::TargetsData>;

struct SourceDescription {
  std::string id;
};

struct Message {
  std::int64_t time = 0;
  Data data;
  std::shared_ptr<const SourceDescription> source = nullptr;
};

using MessagePtr = std::shared_ptr<const Message>;

DataType type_of(const Data& data);

}  // namespace stilltracking::graph
