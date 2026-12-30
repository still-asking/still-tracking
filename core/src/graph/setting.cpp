// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "graph/setting.hpp"

#include <algorithm>
#include <format>
#include <variant>

namespace stilltracking::graph {

namespace {

Refusal wrong_type(const std::string& name, const std::string& expected) {
  return Refusal{.code = "wrong_type",
                 .message = std::format("setting '{}' must be {}", name, expected),
                 .field = name};
}

std::optional<Refusal> check_number(const SettingDescription& description,
                                    const SettingValue& value) {
  const auto* number = std::get_if<double>(&value);
  if (number == nullptr) {
    return wrong_type(description.name, "a number");
  }
  if (description.min && *number < *description.min) {
    return Refusal{.code = "out_of_range",
                   .message = std::format("setting '{}' is '{}', but its minimum is '{}'",
                                          description.name, *number, *description.min),
                   .field = description.name};
  }
  if (description.max && *number > *description.max) {
    return Refusal{.code = "out_of_range",
                   .message = std::format("setting '{}' is '{}', but its maximum is '{}'",
                                          description.name, *number, *description.max),
                   .field = description.name};
  }
  return std::nullopt;
}

std::optional<Refusal> check_choice(const SettingDescription& description,
                                    const SettingValue& value) {
  const auto* choice = std::get_if<std::string>(&value);
  if (choice == nullptr) {
    return wrong_type(description.name, "one of its choices");
  }
  if (std::ranges::find(description.choices, *choice) == description.choices.end()) {
    return Refusal{
        .code = "unknown_choice",
        .message = std::format("setting '{}' has no choice '{}'", description.name, *choice),
        .field = description.name};
  }
  return std::nullopt;
}

std::optional<Refusal> check_value(const SettingDescription& description,
                                   const SettingValue& value) {
  switch (description.type) {
    case SettingType::number:
      return check_number(description, value);
    case SettingType::choice:
      return check_choice(description, value);
    case SettingType::on_off:
      if (!std::holds_alternative<bool>(value)) {
        return wrong_type(description.name, "true or false");
      }
      break;
    case SettingType::text:
      if (!std::holds_alternative<std::string>(value)) {
        return wrong_type(description.name, "a text");
      }
      break;
  }
  return std::nullopt;
}

}  // namespace

Settings default_settings(const std::vector<SettingDescription>& descriptions) {
  Settings settings;
  for (const auto& description : descriptions) {
    if (description.default_value) {
      settings.emplace(description.name, *description.default_value);
    }
  }
  return settings;
}

std::optional<Refusal> check_settings(const std::vector<SettingDescription>& descriptions,
                                      const Settings& settings) {
  for (const auto& [name, value] : settings) {
    const auto description = std::ranges::find(descriptions, name, &SettingDescription::name);
    if (description == descriptions.end()) {
      return Refusal{.code = "unknown_setting",
                     .message = std::format("setting '{}' does not exist", name),
                     .field = name};
    }
    if (auto refusal = check_value(*description, value)) {
      return refusal;
    }
  }
  return std::nullopt;
}

}  // namespace stilltracking::graph
