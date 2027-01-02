// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <stilltracking/driver_description.hpp>
#include <stilltracking/driver_messages.hpp>
#include <stilltracking/refusal.hpp>
#include <stilltracking/setting.hpp>
#include <string>
#include <variant>
#include <vector>

namespace stilltracking::devices {

struct DeviceName {
  std::string program;  // its driver
  std::string key;
};

struct ConnectedDevice {
  std::string program;  // its driver
  std::string key;
  std::string model;
  std::vector<driver::NumberedStream> streams = {};
  Settings applied = {};                      // the values that the device really uses
  std::optional<driver::Health> health = {};  // the last report. empty until the first one
};

using SendSettings = std::function<void(const driver::SettingsRequest&)>;

class ConnectedDevices {
 private:
  struct Entry {
    ConnectedDevice device;
    SendSettings send_settings = {};
  };

  driver::Drivers drivers_;
  mutable std::mutex mutex_;
  std::vector<Entry> entries_;
  std::uint32_t last_number_ = 0;
  std::uint64_t last_request_ = 0;

  Entry* find(const DeviceName& name);

 public:
  explicit ConnectedDevices(driver::Drivers drivers) : drivers_(std::move(drivers)) {}

  // adds all the devices of a driver, or none of them
  std::variant<std::vector<driver::AcceptedDevice>, Refusal> add(
      const driver::ConnectRequest& request);
  // send_settings is used until remove returns, and never by two threads at once
  void start_sending_settings(const driver::ConnectRequest& request,
                              const SendSettings& send_settings);
  void remove(const driver::ConnectRequest& request);

  // does nothing when the device is not connected
  void send_settings(const DeviceName& name, const Settings& values);
  void save_applied(const DeviceName& name, const Settings& applied);
  void save_health(const DeviceName& name, const driver::Health& health);

  std::vector<ConnectedDevice> list() const;
};

}  // namespace stilltracking::devices
