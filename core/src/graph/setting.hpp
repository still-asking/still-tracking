// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "graph/refusal.hpp"

namespace stilltracking::graph {

enum class SettingType { number, on_off, choice, text };

using SettingValue = std::variant<double, bool, std::string>;

using Settings = std::map<std::string, SettingValue>;

struct SettingDescription {
  std::string name;
  SettingType type = SettingType::number;
  std::string unit = {};
  std::string label = {};
  std::string help = {};
  std::optional<double> min = {};
  std::optional<double> max = {};
  std::optional<double> step = {};
  std::vector<std::string> choices = {};
  std::optional<SettingValue> default_value = {};
};

Settings default_settings(const std::vector<SettingDescription>& descriptions);

// refuses the first value that does not fit its description
std::optional<Refusal> check_settings(const std::vector<SettingDescription>& descriptions,
                                      const Settings& settings);

}  // namespace stilltracking::graph
