// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "stilltracking/driver_description.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <stilltracking/json_reader.hpp>
#include <stilltracking/log.hpp>
#include <system_error>
#include <utility>

namespace stilltracking::driver {

namespace {

using json::Field;
using json::read_if_present;
using json::read_list;
using json::read_number;
using json::read_text;
using json::read_text_if_present;
using json::ReadError;
using json::require;

constexpr std::uint64_t supported_format = 1;

constexpr std::array<std::pair<std::string_view, SettingType>, 4> setting_types = {{
    {"number", SettingType::number},
    {"on_off", SettingType::on_off},
    {"choice", SettingType::choice},
    {"text", SettingType::text},
}};

constexpr logging::Logger logger = logging::Logger{"driver"};
constexpr logging::Event description_loaded = logging::Event{"description_loaded"};
constexpr logging::Event description_refused = logging::Event{"description_refused"};

SettingType read_setting_type(const Field& field) {
  const std::string name = read_text(field);
  for (const auto& [known_name, type] : setting_types) {
    if (known_name == name) {
      return type;
    }
  }
  throw ReadError({.code = "unknown_type",
                   .message = std::format("'{}' is not a known type of setting", name),
                   .field = field.path});
}

SettingDescription read_setting(const Field& field) {
  SettingDescription setting{
      .name = read_text(require(field, "name")),
      .type = read_setting_type(require(field, "type")),
      .unit = read_text_if_present(field, "unit"),
      .label = read_text_if_present(field, "label"),
      .help = read_text_if_present(field, "help"),
      .min = read_if_present(field, "min", read_number),
      .max = read_if_present(field, "max", read_number),
      .step = read_if_present(field, "step", read_number),
      .choices = read_list(field, "choices", read_text),
      .default_value = read_if_present(field, "default", json::read_setting_value)};

  // a new source is saved with all its settings, so each one needs a value
  const std::string path = field.path + "/default";
  if (!setting.default_value) {
    throw ReadError({.code = "missing_field",
                     .message = std::format("setting '{}' has no default", setting.name),
                     .field = path});
  }
  if (auto refusal = check_settings({setting}, {{setting.name, *setting.default_value}})) {
    refusal->field = path;
    throw ReadError(*std::move(refusal));
  }
  return setting;
}

StreamDescription read_stream(const Field& field) {
  return StreamDescription{.key = read_text(require(field, "key")),
                           .type = read_text(require(field, "type")),
                           .level = read_text(require(field, "level"))};
}

ModelDescription read_model(const Field& field) {
  return ModelDescription{.key = read_text(require(field, "key")),
                          .name = read_text(require(field, "name")),
                          .requirements = read_list(field, "requirements", read_text),
                          .streams = read_list(field, "streams", read_stream),
                          .settings = read_list(field, "settings", read_setting)};
}

DriverDescription read_driver(const Field& field) {
  // first, because the rest of a newer format may look different
  json::check_format(field, supported_format, "driver description");
  DriverDescription driver{.program = read_text(require(field, "program")),
                           .name = read_text(require(field, "name")),
                           .models = read_list(field, "models", read_model)};

  std::set<std::string> known;
  for (const auto& model : driver.models) {
    if (!known.insert(model.key).second) {
      throw ReadError({.code = "already_exists",
                       .message = std::format("model '{}' is described twice", model.key),
                       .field = "/models"});
    }
  }
  return driver;
}

std::variant<DriverDescription, Refusal> load_description(const std::filesystem::path& path) {
  std::ifstream file(path);
  const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  return read_description(text);
}

}  // namespace

const ModelDescription* find_model(const Drivers& drivers, const DeviceModel& model) {
  const auto driver = drivers.find(model.program);
  if (driver == drivers.end()) {
    return nullptr;
  }
  const auto& models = driver->second.models;
  const auto found = std::ranges::find(models, model.key, &ModelDescription::key);
  return found == models.end() ? nullptr : &*found;
}

std::variant<DriverDescription, Refusal> read_description(std::string_view text) {
  return json::read_document(text, read_driver);
}

Drivers load_descriptions(const std::filesystem::path& folder) {
  Drivers drivers;
  std::error_code problem;
  for (const auto& entry : std::filesystem::directory_iterator(folder, problem)) {
    const auto path = entry.path() / "driver.json";
    if (!std::filesystem::exists(path)) {
      continue;
    }
    auto result = load_description(path);
    if (const auto* refusal = std::get_if<Refusal>(&result)) {
      logger.error(description_refused, refusal->message,
                   {{"path", path.string()}, {"code", refusal->code}, {"field", refusal->field}});
      continue;
    }
    auto& driver = std::get<DriverDescription>(result);
    logger.info(description_loaded, "driver description loaded",
                {{"path", path.string()}, {"program", driver.program}});
    drivers.insert_or_assign(driver.program, std::move(driver));
  }
  if (problem) {
    logger.error(description_refused, "the folder of the drivers cannot be read",
                 {{"path", folder.string()}, {"reason", problem.message()}});
  }
  return drivers;
}

}  // namespace stilltracking::driver
