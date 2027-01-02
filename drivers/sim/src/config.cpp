// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "config.hpp"

#include <cstdint>
#include <stilltracking/json_reader.hpp>

namespace stilltracking::drivers::sim {

namespace {

constexpr std::uint64_t supported_format = 1;

Config read_config(const json::Field& root) {
  json::check_format(root, supported_format, "configuration file");
  Config config{.core = config::read_address(json::require(root, "core")),
                .driver_key = json::read_text(json::require(root, "driver_key")),
                .devices = {}};
  for (const auto& device : json::read_items(json::require(root, "devices"))) {
    config.devices.push_back(json::read_text(device));
  }
  return config;
}

std::string write_config(const Config& config) {
  constexpr int spaces_per_level = 2;
  const json::Json json = {{"format", supported_format},
                           {"core", config::write_address(config.core)},
                           {"driver_key", config.driver_key.string()},
                           {"devices", config.devices}};
  return json.dump(spaces_per_level) + "\n";
}

}  // namespace

std::variant<Config, Refusal> open_config(const std::filesystem::path& path) {
  const auto text = config::read_or_create(path, write_config(Config{}));
  if (const auto* refusal = std::get_if<Refusal>(&text)) {
    return *refusal;
  }
  auto result = json::read_document(std::get<std::string>(text), read_config);
  if (auto* config = std::get_if<Config>(&result)) {
    config->driver_key = std::filesystem::absolute(path).parent_path() / config->driver_key;
  }
  return result;
}

}  // namespace stilltracking::drivers::sim
