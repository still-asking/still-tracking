// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <filesystem>
#include <stilltracking/refusal.hpp>
#include <string>
#include <variant>

namespace stilltracking::config {

struct DriverKey {
  std::string value;
};

std::variant<DriverKey, Refusal> open_driver_key(const std::filesystem::path& path);

}  // namespace stilltracking::config
