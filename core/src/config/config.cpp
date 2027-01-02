// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "config/config.hpp"

#include <cstdint>
#include <stilltracking/json_reader.hpp>
#include <string>

namespace stilltracking::config {

namespace {

using json::Field;
using json::Json;
using json::read_text;
using json::require;

constexpr std::uint64_t supported_format = 1;

Config read_config(const Field& root) {
  json::check_format(root, supported_format, "configuration file");
  return Config{.project = read_text(require(root, "project")),
                .drivers = read_text(require(root, "drivers")),
                .driver_key = read_text(require(root, "driver_key")),
                .driver_address = read_address(require(root, "driver_address"))};
}

std::string write_config(const Config& config) {
  constexpr int spaces_per_level = 2;
  const Json json = {{"format", supported_format},
                     {"project", config.project.string()},
                     {"drivers", config.drivers.string()},
                     {"driver_key", config.driver_key.string()},
                     {"driver_address", write_address(config.driver_address)}};
  return json.dump(spaces_per_level) + "\n";
}

}  // namespace

std::variant<Config, Refusal> open_config(const std::filesystem::path& path) {
  const auto text = read_or_create(path, write_config(Config{}));
  if (const auto* refusal = std::get_if<Refusal>(&text)) {
    return *refusal;
  }
  auto result = json::read_document(std::get<std::string>(text), read_config);
  if (auto* config = std::get_if<Config>(&result)) {
    const auto folder = std::filesystem::absolute(path).parent_path();
    // a path that is already absolute stays as it is
    config->project = folder / config->project;
    config->drivers = folder / config->drivers;
    config->driver_key = folder / config->driver_key;
  }
  return result;
}

}  // namespace stilltracking::config
