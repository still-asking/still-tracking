// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "stilltracking/json_reader.hpp"

#include <utility>

namespace stilltracking::json {

ReadError::ReadError(Refusal refusal)
    : std::runtime_error(refusal.message), refusal_(std::move(refusal)) {}

ReadError wrong_type(const Field& field, std::string_view expected) {
  // the path of the whole document is empty
  const std::string name = field.path.empty() ? "/" : field.path;
  return ReadError({.code = "wrong_type",
                    .message = std::format("'{}' must be of type {}", name, expected),
                    .field = field.path});
}

std::optional<Field> find(const Field& parent, const std::string& key) {
  if (!parent.value->is_object()) {
    throw wrong_type(parent, "an object");
  }
  const auto found = parent.value->find(key);
  if (found == parent.value->end()) {
    return std::nullopt;
  }
  return Field{.value = &*found, .path = std::format("{}/{}", parent.path, key)};
}

Field require(const Field& parent, const std::string& key) {
  auto field = find(parent, key);
  if (!field) {
    const std::string path = std::format("{}/{}", parent.path, key);
    throw ReadError({.code = "missing_field",
                     .message = std::format("field '{}' is missing", path),
                     .field = path});
  }
  return *std::move(field);
}

std::string read_text(const Field& field) {
  if (!field.value->is_string()) {
    throw wrong_type(field, "a text");
  }
  return field.value->get<std::string>();
}

double read_number(const Field& field) {
  if (!field.value->is_number()) {
    throw wrong_type(field, "a number");
  }
  return field.value->get<double>();
}

std::uint64_t read_whole_number(const Field& field) {
  if (!field.value->is_number_unsigned()) {
    throw wrong_type(field, "a positive whole number");
  }
  return field.value->get<std::uint64_t>();
}

std::vector<Field> read_items(const Field& field) {
  if (!field.value->is_array()) {
    throw wrong_type(field, "a list");
  }
  std::vector<Field> items;
  for (const auto& item : *field.value) {
    items.push_back(Field{.value = &item, .path = std::format("{}/{}", field.path, items.size())});
  }
  return items;
}

SettingValue read_setting_value(const Field& field) {
  if (field.value->is_boolean()) {
    return field.value->get<bool>();
  }
  if (field.value->is_number()) {
    return field.value->get<double>();
  }
  if (field.value->is_string()) {
    return field.value->get<std::string>();
  }
  throw wrong_type(field, "a number, true, false or a text");
}

Settings read_settings(const Field& field) {
  if (!field.value->is_object()) {
    throw wrong_type(field, "an object");
  }
  Settings settings;
  for (const auto& [name, value] : field.value->items()) {
    settings.emplace(name, read_setting_value(Field{
                               .value = &value, .path = std::format("{}/{}", field.path, name)}));
  }
  return settings;
}

std::string read_text_if_present(const Field& parent, const std::string& key) {
  const auto field = find(parent, key);
  return field ? read_text(*field) : std::string{};
}

void check_format(const Field& root, std::uint64_t supported, std::string_view document) {
  const Field format = require(root, "format");
  const std::uint64_t version = read_whole_number(format);
  if (version != supported) {
    throw ReadError({.code = "unsupported_format",
                     .message = std::format(
                         "the {} has format '{}', but this StillTracking version reads format '{}'",
                         document, version, supported),
                     .field = format.path});
  }
}

}  // namespace stilltracking::json
