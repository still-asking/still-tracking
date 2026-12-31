// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "devices/connected_devices.hpp"

#include <algorithm>
#include <format>

namespace stilltracking::devices {

std::variant<std::vector<driver::AcceptedDevice>, Refusal> ConnectedDevices::add(
    const driver::ConnectRequest& request) {
  if (!drivers_.contains(request.program)) {
    return Refusal{.code = "unknown_driver",
                   .message = std::format("driver '{}' has no description file", request.program),
                   .field = "/program"};
  }

  const std::scoped_lock lock(mutex_);
  // a copy, so that nothing changes when one device is refused
  auto devices = devices_;
  auto number = last_number_;
  std::vector<driver::AcceptedDevice> accepted;
  for (const auto& device : request.devices) {
    const auto* model =
        driver::find_model(drivers_, {.program = request.program, .key = device.model});
    if (model == nullptr) {
      return Refusal{
          .code = "unknown_model",
          .message = std::format("driver '{}' has no model '{}'", request.program, device.model),
          .field = "/devices"};
    }
    if (std::ranges::any_of(devices, [&](const auto& other) {
          return other.program == request.program && other.key == device.key;
        })) {
      return Refusal{.code = "already_connected",
                     .message = std::format("device '{}' is already connected", device.key),
                     .field = "/devices"};
    }

    std::vector<driver::NumberedStream> streams;
    for (const auto& stream : model->streams) {
      streams.push_back({.key = stream.key, .number = ++number});
    }
    accepted.push_back({.key = device.key, .streams = streams});
    devices.push_back({.program = request.program,
                       .key = device.key,
                       .model = device.model,
                       .streams = std::move(streams)});
  }

  devices_ = std::move(devices);
  last_number_ = number;
  return accepted;
}

void ConnectedDevices::remove(const driver::ConnectRequest& request) {
  const std::scoped_lock lock(mutex_);
  std::erase_if(devices_, [&](const auto& device) {
    return device.program == request.program &&
           std::ranges::find(request.devices, device.key, &driver::Device::key) !=
               request.devices.end();
  });
}

std::vector<ConnectedDevice> ConnectedDevices::list() const {
  const std::scoped_lock lock(mutex_);
  return devices_;
}

}  // namespace stilltracking::devices
