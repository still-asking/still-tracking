// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "config/config.hpp"

#include <format>
#include <fstream>
#include <iterator>
#include <limits>
#include <optional>
#include <stilltracking/json_reader.hpp>
#include <system_error>

namespace stilltracking::config {

namespace {

using json::Field;
using json::Json;
using json::read_text;
using json::require;

constexpr std::uint64_t supported_format = 1;

std::uint16_t read_port(const Field& field) {
  const auto port = json::read_whole_number(field);
  if (port == 0 || port > std::numeric_limits<std::uint16_t>::max()) {
    throw json::wrong_type(field, "a port from 1 to 65535");
  }
  return static_cast<std::uint16_t>(port);
}

Config read_config(const Field& root) {
  json::check_format(root, supported_format, "configuration file");
  const auto address = require(root, "driver_address");
  return Config{.project = read_text(require(root, "project")),
                .drivers = read_text(require(root, "drivers")),
                .driver_key = read_text(require(root, "driver_key")),
                .driver_address = {.host = read_text(require(address, "host")),
                                   .port = read_port(require(address, "port"))}};
}

std::string write_config(const Config& config) {
  constexpr int spaces_per_level = 2;
  const Json json = {
      {"format", supported_format},
      {"project", config.project.string()},
      {"drivers", config.drivers.string()},
      {"driver_key", config.driver_key.string()},
      {"driver_address",
       {{"host", config.driver_address.host}, {"port", config.driver_address.port}}}};
  return json.dump(spaces_per_level) + "\n";
}

std::optional<Refusal> create_file(const std::filesystem::path& path) {
  std::ofstream file(path);
  file << write_config(Config{});
  file.close();
  if (!file) {
    return Refusal{.code = "unwritable_file",
                   .message = std::format("file '{}' could not be created", path.string()),
                   .field = ""};
  }
  return std::nullopt;
}

}  // namespace

std::variant<Config, Refusal> open_config(const std::filesystem::path& path) {
  std::error_code ignored;
  if (!std::filesystem::exists(path, ignored)) {
    if (auto refusal = create_file(path)) {
      return *std::move(refusal);
    }
  }

  std::ifstream file(path);
  if (!file) {
    return Refusal{.code = "unreadable_file",
                   .message = std::format("file '{}' could not be read", path.string()),
                   .field = ""};
  }
  const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  auto result = json::read_document(text, read_config);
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
