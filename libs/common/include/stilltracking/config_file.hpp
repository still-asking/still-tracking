// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <cstdint>
#include <filesystem>
#include <stilltracking/json_reader.hpp>
#include <stilltracking/refusal.hpp>
#include <string>
#include <variant>

namespace stilltracking::config {

constexpr std::uint16_t default_driver_port = 7450;

struct Address {
  std::string host;
  std::uint16_t port = 0;
};

Address read_address(const json::Field& field);
json::Json write_address(const Address& address);

// creates the file with default_text when it does not exist
std::variant<std::string, Refusal> read_or_create(const std::filesystem::path& path,
                                                  const std::string& default_text);

}  // namespace stilltracking::config
