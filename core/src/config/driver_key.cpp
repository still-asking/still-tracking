// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "config/driver_key.hpp"

#include <nanoid/nanoid.h>

#include <cstddef>
#include <format>
#include <fstream>
#include <optional>
#include <stilltracking/log.hpp>
#include <system_error>

namespace stilltracking::config {

namespace {

constexpr logging::Logger logger = logging::Logger{"config"};
constexpr logging::Event driver_key_created = logging::Event{"driver_key_created"};

// more than 256 random bits, from the secure source of the system
constexpr std::size_t key_length = 43;

std::optional<Refusal> create_file(const std::filesystem::path& path) {
  std::ofstream file(path);
  std::error_code error;
  // before the key is written, so that nobody else can read it in between
  std::filesystem::permissions(
      path, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, error);
  if (!error) {
    file << nanoid::generate(key_length) << "\n";
  }
  file.close();
  if (error || !file) {
    return Refusal{.code = "unwritable_file",
                   .message = std::format("file '{}' could not be created", path.string()),
                   .field = ""};
  }
  logger.info(driver_key_created, "driver key created", {{"path", path.string()}});
  return std::nullopt;
}

}  // namespace

std::variant<DriverKey, Refusal> open_driver_key(const std::filesystem::path& path) {
  std::error_code ignored;
  if (!std::filesystem::exists(path, ignored)) {
    if (auto refusal = create_file(path)) {
      return *std::move(refusal);
    }
  }

  DriverKey key;
  // reads up to the first space or end of line. an empty key would accept every driver
  if (!(std::ifstream(path) >> key.value)) {
    return Refusal{.code = "unreadable_key",
                   .message = std::format("file '{}' has no key", path.string()),
                   .field = ""};
  }
  return key;
}

}  // namespace stilltracking::config
