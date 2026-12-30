// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "graph/message.hpp"
#include "graph/setting.hpp"

namespace stilltracking::graph {
struct Port {
  std::string name;
  DataType type = DataType::detections;
};
struct Result {
  std::string output;
  MessagePtr message;
};
struct OperatorDescription {
  std::string type;
  std::vector<Port> inputs = {};
  std::vector<Port> outputs = {};
  std::vector<SettingDescription> settings = {};
  std::optional<std::chrono::milliseconds> tick_period = {};
};

class Operator {
 public:
  Operator() = default;
  Operator(const Operator&) = delete;
  Operator& operator=(const Operator&) = delete;
  Operator(Operator&&) = delete;
  Operator& operator=(Operator&&) = delete;
  virtual ~Operator() = default;

  virtual std::vector<Result> on_data(std::string_view input, const MessagePtr& message) = 0;
  virtual std::vector<Result> on_tick(std::int64_t /*time*/) {
    return {};
  }
  virtual void on_settings(const Settings&) {};
};

}  // namespace stilltracking::graph
