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

// TODO: one key shared by all the drivers, in a file that they read too, is a simple solution for
// now. it should be replaced: each driver would have its own key, accepted once by a person, and
// the connection would be encrypted
struct DriverKey {
  std::string value;
};

std::variant<DriverKey, Refusal> open_driver_key(const std::filesystem::path& path);

}  // namespace stilltracking::config
