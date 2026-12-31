// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <nlohmann/json.hpp>
#include <optional>
#include <stdexcept>
#include <stilltracking/refusal.hpp>
#include <stilltracking/setting.hpp>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// reads JSON and says exactly where a problem is
namespace stilltracking::json {

// keeps the keys in the order they are written
using Json = nlohmann::ordered_json;

// stops the reading at the first problem. read_document turns it into a refusal
class ReadError : public std::runtime_error {
 private:
  Refusal refusal_;

 public:
  explicit ReadError(Refusal refusal);

  const Refusal& refusal() const {
    return refusal_;
  }
};

// a value of the document and where it is, such as /spaces/0/sources/1/name
struct Field {
  const Json* value = nullptr;
  std::string path;
};

ReadError wrong_type(const Field& field, std::string_view expected);

std::optional<Field> find(const Field& parent, const std::string& key);
Field require(const Field& parent, const std::string& key);

std::string read_text(const Field& field);
double read_number(const Field& field);
std::uint64_t read_whole_number(const Field& field);
std::vector<Field> read_items(const Field& field);
SettingValue read_setting_value(const Field& field);
Settings read_settings(const Field& field);

// an optional text, empty when it is absent
std::string read_text_if_present(const Field& parent, const std::string& key);

// refuses a document whose "format" is not the supported one. document is its name for people
void check_format(const Field& root, std::uint64_t supported, std::string_view document);

// an optional list of objects, empty when it is absent
template <typename T>
std::vector<T> read_list(const Field& parent, const std::string& key, T (*read_one)(const Field&)) {
  std::vector<T> list;
  if (const auto field = find(parent, key)) {
    for (const auto& item : read_items(*field)) {
      list.push_back(read_one(item));
    }
  }
  return list;
}

// an optional object, nothing when it is absent
template <typename T>
std::optional<T> read_if_present(const Field& parent, const std::string& key,
                                 T (*read_one)(const Field&)) {
  const auto field = find(parent, key);
  return field ? std::optional<T>(read_one(*field)) : std::nullopt;
}

template <std::size_t Size>
std::array<double, Size> read_numbers(const Field& field) {
  const auto items = read_items(field);
  if (items.size() != Size) {
    throw wrong_type(field, std::format("a list of {} numbers", Size));
  }
  std::array<double, Size> numbers = {};
  for (std::size_t i = 0; i < Size; ++i) {
    numbers.at(i) = read_number(items.at(i));
  }
  return numbers;
}

template <typename T>
std::variant<T, Refusal> read_document(std::string_view text, T (*read_root)(const Field&)) {
  try {
    const Json json = Json::parse(text);
    return read_root(Field{.value = &json, .path = ""});
  } catch (const ReadError& error) {
    return error.refusal();
  } catch (const Json::exception& error) {
    // the text of the error gives the line and the column
    return Refusal{.code = "invalid_json", .message = error.what(), .field = ""};
  }
}

}  // namespace stilltracking::json
