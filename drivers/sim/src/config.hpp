// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <filesystem>
#include <stilltracking/config_file.hpp>
#include <stilltracking/refusal.hpp>
#include <string>
#include <variant>
#include <vector>

namespace stilltracking::drivers::sim {

// in the file, a relative path starts from the folder of the file
struct Config {
  config::Address core = {.host = "127.0.0.1", .port = config::default_driver_port};
  std::filesystem::path driver_key = "driver.key";  // created by the core
  std::vector<std::string> devices = {"SIM-0001"};  // their keys
};

// creates the file with the values above when it does not exist. the path returned is absolute
std::variant<Config, Refusal> open_config(const std::filesystem::path& path);

}  // namespace stilltracking::drivers::sim
