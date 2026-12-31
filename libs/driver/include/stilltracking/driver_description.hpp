// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <filesystem>
#include <map>
#include <stilltracking/refusal.hpp>
#include <stilltracking/setting.hpp>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// what a driver can do, as its driver.json file describes it
namespace stilltracking::driver {

struct StreamDescription {
  std::string key;
  std::string type;
  std::string level;  // measurements or detections: where it enters the graph
};

struct ModelDescription {
  std::string key;
  std::string name;
  std::vector<std::string> requirements = {};
  std::vector<StreamDescription> streams = {};
  std::vector<SettingDescription> settings = {};
};

struct DriverDescription {
  std::string program;
  std::string name;
  std::vector<ModelDescription> models = {};
};

struct DeviceModel {
  std::string program;
  std::string key;
};

// by program
using Drivers = std::map<std::string, DriverDescription>;

const ModelDescription* find_model(const Drivers& drivers, const DeviceModel& model);

std::variant<DriverDescription, Refusal> read_description(std::string_view text);

Drivers load_descriptions(const std::filesystem::path& folder);

}  // namespace stilltracking::driver
