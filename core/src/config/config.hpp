// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <cstdint>
#include <filesystem>
#include <stilltracking/refusal.hpp>
#include <string>
#include <variant>

namespace stilltracking::config {

constexpr std::uint16_t default_driver_port = 7450;

struct Address {
  std::string host;
  std::uint16_t port = 0;
};

// in the file, a relative path starts from the folder of the file
struct Config {
  std::filesystem::path project = "project.json";
  std::filesystem::path drivers = "drivers";
  std::filesystem::path driver_key = "driver.key";
  Address driver_address = {.host = "127.0.0.1",
                            .port = default_driver_port};  // where the core waits for drivers
};

// creates the file with the values above when it does not exist. the paths returned are absolute
std::variant<Config, Refusal> open_config(const std::filesystem::path& path);

}  // namespace stilltracking::config
