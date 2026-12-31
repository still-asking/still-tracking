// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "project/project_json.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <nlohmann/json.hpp>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "graph/message.hpp"
#include "graph/setting.hpp"

namespace stilltracking::project {

namespace {

constexpr std::uint64_t supported_format = 1;

constexpr std::array<std::pair<std::string_view, graph::DataType>, 2> data_types = {{
    {"detections", graph::DataType::detections},
    {"targets", graph::DataType::targets},
}};

// ---- reading ----

// stops the reading at the first problem. read turns it into a refusal
class ReadError : public std::runtime_error {
 private:
  graph::Refusal refusal_;

 public:
  explicit ReadError(graph::Refusal refusal)
      : std::runtime_error(refusal.message), refusal_(std::move(refusal)) {}

  const graph::Refusal& refusal() const {
    return refusal_;
  }
};

// a value of the file and where it is, such as /spaces/0/sources/1/name
struct Field {
  const Json* value = nullptr;
  std::string path;
};

ReadError wrong_type(const Field& field, std::string_view expected) {
  // the path of the whole file is empty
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

// an optional text, empty when it is not in the file
std::string read_text_if_present(const Field& parent, const std::string& key) {
  const auto field = find(parent, key);
  return field ? read_text(*field) : std::string{};
}

// an optional list of objects, empty when it is not in the file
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

// an optional object, nothing when it is not in the file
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

graph::DataType read_data_type(const Field& field) {
  const std::string name = read_text(field);
  for (const auto& [known_name, type] : data_types) {
    if (known_name == name) {
      return type;
    }
  }
  throw ReadError({.code = "unknown_type",
                   .message = std::format("'{}' is not a known type of data", name),
                   .field = field.path});
}

graph::Settings read_settings(const Field& parent) {
  graph::Settings settings;
  const auto field = find(parent, "settings");
  if (!field) {
    return settings;
  }
  if (!field->value->is_object()) {
    throw wrong_type(*field, "an object");
  }
  for (const auto& [name, value] : field->value->items()) {
    if (value.is_boolean()) {
      settings.emplace(name, value.template get<bool>());
    } else if (value.is_number()) {
      settings.emplace(name, value.template get<double>());
    } else if (value.is_string()) {
      settings.emplace(name, value.template get<std::string>());
    } else {
      throw wrong_type(Field{.value = &value, .path = std::format("{}/{}", field->path, name)},
                       "a number, true, false or a text");
    }
  }
  return settings;
}

Pose read_pose(const Field& field) {
  return Pose{.position = read_numbers<3>(require(field, "position")),
              .rotation = read_numbers<4>(require(field, "rotation"))};
}

CanvasPosition read_canvas(const Field& field) {
  return CanvasPosition{.x = read_number(require(field, "x")),
                        .y = read_number(require(field, "y"))};
}

DeviceModel read_model(const Field& field) {
  return DeviceModel{.program = read_text(require(field, "program")),
                     .key = read_text(require(field, "key"))};
}

DeviceLink read_device(const Field& field) {
  return DeviceLink{.program = read_text(require(field, "program")),
                    .key = read_text(require(field, "key")),
                    .stream = read_text(require(field, "stream"))};
}

Region read_region(const Field& field) {
  return Region{.id = read_text(require(field, "id")),
                .name = read_text(require(field, "name")),
                .comment = read_text_if_present(field, "comment")};
}

Source read_source(const Field& field) {
  return Source{.id = read_text(require(field, "id")),
                .name = read_text(require(field, "name")),
                .comment = read_text_if_present(field, "comment"),
                .type = read_data_type(require(field, "type")),
                .canvas = read_canvas(require(field, "canvas")),
                .model = read_model(require(field, "model")),
                .pose = read_if_present(field, "pose", read_pose),
                .device = read_if_present(field, "device", read_device),
                .settings = read_settings(field)};
}

Operator read_operator(const Field& field) {
  return Operator{.id = read_text(require(field, "id")),
                  .name = read_text(require(field, "name")),
                  .comment = read_text_if_present(field, "comment"),
                  .type = read_text(require(field, "type")),
                  .canvas = read_canvas(require(field, "canvas")),
                  .settings = read_settings(field)};
}

Connection read_connection(const Field& field) {
  return Connection{.from = read_text(require(field, "from")),
                    .output = read_text_if_present(field, "output"),
                    .to = read_text(require(field, "to")),
                    .input = read_text_if_present(field, "input"),
                    .comment = read_text_if_present(field, "comment")};
}

Space read_space(const Field& field) {
  return Space{.id = read_text(require(field, "id")),
               .name = read_text(require(field, "name")),
               .comment = read_text_if_present(field, "comment"),
               .regions = read_list(field, "regions", read_region),
               .sources = read_list(field, "sources", read_source),
               .operators = read_list(field, "operators", read_operator),
               .connections = read_list(field, "connections", read_connection)};
}

Project read_project(const Field& field) {
  // first, because the rest of a newer format may look different
  const Field format = require(field, "format");
  const std::uint64_t version = read_whole_number(format);
  if (version != supported_format) {
    throw ReadError(
        {.code = "unsupported_format",
         .message = std::format(
             "the project file has format '{}', but this StillTracking version reads format '{}'",
             version, supported_format),
         .field = format.path});
  }
  return Project{.revision = read_whole_number(require(field, "revision")),
                 .id = read_text(require(field, "id")),
                 .name = read_text(require(field, "name")),
                 .comment = read_text_if_present(field, "comment"),
                 .spaces = read_list(field, "spaces", read_space)};
}

// ---- writing ----

std::string_view data_type_name(graph::DataType type) {
  for (const auto& [name, known_type] : data_types) {
    if (known_type == type) {
      return name;
    }
  }
  throw std::logic_error("this type of data has no name in the project file");
}

// a whole number is written 25 and not 25.0.
Json number_to_json(double number) {
  constexpr double largest_exact = 9007199254740992;  // 2^53, far below the limit
  if (std::trunc(number) == number && std::abs(number) <= largest_exact) {
    return static_cast<std::int64_t>(number);
  }
  return number;
}

template <std::size_t Size>
Json numbers_to_json(const std::array<double, Size>& numbers) {
  Json json = Json::array();
  for (const double number : numbers) {
    json.push_back(number_to_json(number));
  }
  return json;
}

void add_text_if_any(Json& json, const std::string& key, const std::string& text) {
  if (!text.empty()) {
    json[key] = text;
  }
}

template <typename T>
void add_list_if_any(Json& json, const std::string& key, const std::vector<T>& list,
                     Json (*write_one)(const T&)) {
  for (const auto& item : list) {
    json[key].push_back(write_one(item));
  }
}

void add_settings_if_any(Json& json, const graph::Settings& settings) {
  if (!settings.empty()) {
    json["settings"] = write_settings(settings);
  }
}

Json write_region(const Region& region) {
  Json json = {{"id", region.id}, {"name", region.name}};
  add_text_if_any(json, "comment", region.comment);
  return json;
}

Json write_source(const Source& source) {
  Json json = {{"id", source.id}, {"name", source.name}};
  add_text_if_any(json, "comment", source.comment);
  json["type"] = data_type_name(source.type);
  json["canvas"] = write_canvas(source.canvas);
  json["model"] = {{"program", source.model.program}, {"key", source.model.key}};
  if (source.pose) {
    json["pose"] = {{"position", numbers_to_json(source.pose->position)},
                    {"rotation", numbers_to_json(source.pose->rotation)}};
  }
  if (source.device) {
    json["device"] = {{"program", source.device->program},
                      {"key", source.device->key},
                      {"stream", source.device->stream}};
  }
  add_settings_if_any(json, source.settings);
  return json;
}

Json write_space(const Space& space) {
  Json json = {{"id", space.id}, {"name", space.name}};
  add_text_if_any(json, "comment", space.comment);
  add_list_if_any(json, "regions", space.regions, write_region);
  add_list_if_any(json, "sources", space.sources, write_source);
  add_list_if_any(json, "operators", space.operators, write_operator);
  add_list_if_any(json, "connections", space.connections, write_connection);
  return json;
}

}  // namespace

std::variant<Project, graph::Refusal> read(std::string_view text) {
  try {
    const Json json = Json::parse(text);
    return read_project(Field{.value = &json, .path = ""});
  } catch (const ReadError& error) {
    return error.refusal();
  } catch (const Json::exception& error) {
    // the text of the error gives the line and the column
    return graph::Refusal{.code = "invalid_json", .message = error.what(), .field = ""};
  }
}

Json write_settings(const graph::Settings& settings) {
  Json json = Json::object();
  for (const auto& [name, value] : settings) {
    if (const auto* number = std::get_if<double>(&value)) {
      json[name] = number_to_json(*number);
    } else if (const auto* on = std::get_if<bool>(&value)) {
      json[name] = *on;
    } else {
      json[name] = std::get<std::string>(value);
    }
  }
  return json;
}

Json write_canvas(const CanvasPosition& canvas) {
  return {{"x", number_to_json(canvas.x)}, {"y", number_to_json(canvas.y)}};
}

Json write_operator(const Operator& op) {
  Json json = {{"id", op.id}, {"name", op.name}};
  add_text_if_any(json, "comment", op.comment);
  json["type"] = op.type;
  json["canvas"] = write_canvas(op.canvas);
  add_settings_if_any(json, op.settings);
  return json;
}

Json write_connection(const Connection& connection) {
  Json json = {{"from", connection.from}};
  add_text_if_any(json, "output", connection.output);
  json["to"] = connection.to;
  add_text_if_any(json, "input", connection.input);
  add_text_if_any(json, "comment", connection.comment);
  return json;
}

std::string write(const Project& project) {
  Json json = {{"format", supported_format},
               {"revision", project.revision},
               {"id", project.id},
               {"name", project.name}};
  add_text_if_any(json, "comment", project.comment);
  add_list_if_any(json, "spaces", project.spaces, write_space);

  constexpr int spaces_per_level = 2;
  return json.dump(spaces_per_level) + "\n";
}

}  // namespace stilltracking::project
