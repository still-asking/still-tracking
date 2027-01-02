// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include <format>
#include <fstream>
#include <iterator>
#include <limits>
#include <stilltracking/config_file.hpp>
#include <system_error>

namespace stilltracking::config {

Address read_address(const json::Field& field) {
  const auto port_field = json::require(field, "port");
  const auto port = json::read_whole_number(port_field);
  if (port == 0 || port > std::numeric_limits<std::uint16_t>::max()) {
    throw json::wrong_type(port_field, "a port from 1 to 65535");
  }
  return Address{.host = json::read_text(json::require(field, "host")),
                 .port = static_cast<std::uint16_t>(port)};
}

json::Json write_address(const Address& address) {
  return {{"host", address.host}, {"port", address.port}};
}

std::variant<std::string, Refusal> read_or_create(const std::filesystem::path& path,
                                                  const std::string& default_text) {
  std::error_code ignored;
  if (!std::filesystem::exists(path, ignored)) {
    std::ofstream file(path);
    file << default_text;
    file.close();
    if (!file) {
      return Refusal{.code = "unwritable_file",
                     .message = std::format("file '{}' could not be created", path.string()),
                     .field = ""};
    }
  }

  std::ifstream file(path);
  if (!file) {
    return Refusal{.code = "unreadable_file",
                   .message = std::format("file '{}' could not be read", path.string()),
                   .field = ""};
  }
  return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

}  // namespace stilltracking::config
