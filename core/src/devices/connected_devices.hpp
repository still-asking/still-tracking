// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <cstdint>
#include <mutex>
#include <stilltracking/driver_description.hpp>
#include <stilltracking/driver_messages.hpp>
#include <stilltracking/refusal.hpp>
#include <string>
#include <variant>
#include <vector>

namespace stilltracking::devices {

struct ConnectedDevice {
  std::string program;  // its driver
  std::string key;
  std::string model;
  std::vector<driver::NumberedStream> streams = {};
};

// any thread can use it
class ConnectedDevices {
 private:
  driver::Drivers drivers_;
  mutable std::mutex mutex_;
  std::vector<ConnectedDevice> devices_;
  std::uint32_t last_number_ = 0;  // a number is never used twice, even when a device returns

 public:
  explicit ConnectedDevices(driver::Drivers drivers) : drivers_(std::move(drivers)) {}

  // adds all the devices of a driver, or none of them
  std::variant<std::vector<driver::AcceptedDevice>, Refusal> add(
      const driver::ConnectRequest& request);
  void remove(const driver::ConnectRequest& request);

  std::vector<ConnectedDevice> list() const;
};

}  // namespace stilltracking::devices
