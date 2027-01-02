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
  auto entries = entries_;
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
    if (std::ranges::any_of(entries, [&](const auto& other) {
          return other.device.program == request.program && other.device.key == device.key;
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
    entries.push_back({.device = {.program = request.program,
                                  .key = device.key,
                                  .model = device.model,
                                  .streams = std::move(streams)}});
  }

  entries_ = std::move(entries);
  last_number_ = number;
  return accepted;
}

ConnectedDevices::Entry* ConnectedDevices::find(const DeviceName& name) {
  const auto found = std::ranges::find_if(entries_, [&](const auto& entry) {
    return entry.device.program == name.program && entry.device.key == name.key;
  });
  return found == entries_.end() ? nullptr : &*found;
}

void ConnectedDevices::start_sending_settings(const driver::ConnectRequest& request,
                                              const SendSettings& send_settings) {
  const std::scoped_lock lock(mutex_);
  for (const auto& device : request.devices) {
    if (auto* entry = find({.program = request.program, .key = device.key})) {
      entry->send_settings = send_settings;
    }
  }
}

void ConnectedDevices::remove(const driver::ConnectRequest& request) {
  const std::scoped_lock lock(mutex_);
  std::erase_if(entries_, [&](const auto& entry) {
    return entry.device.program == request.program &&
           std::ranges::find(request.devices, entry.device.key, &driver::Device::key) !=
               request.devices.end();
  });
}

void ConnectedDevices::send_settings(const DeviceName& name, const Settings& values) {
  const std::scoped_lock lock(mutex_);
  const auto* entry = find(name);
  if (entry != nullptr && entry->send_settings) {
    entry->send_settings(
        driver::SettingsRequest{.request = ++last_request_, .device = name.key, .values = values});
  }
}

void ConnectedDevices::save_applied(const DeviceName& name, const Settings& applied) {
  const std::scoped_lock lock(mutex_);
  if (auto* entry = find(name)) {
    for (const auto& [setting, value] : applied) {
      entry->device.applied[setting] = value;
    }
  }
}

void ConnectedDevices::save_health(const DeviceName& name, const driver::Health& health) {
  const std::scoped_lock lock(mutex_);
  if (auto* entry = find(name)) {
    entry->device.health = health;
  }
}

std::vector<ConnectedDevice> ConnectedDevices::list() const {
  const std::scoped_lock lock(mutex_);
  std::vector<ConnectedDevice> devices;
  for (const auto& entry : entries_) {
    devices.push_back(entry.device);
  }
  return devices;
}

}  // namespace stilltracking::devices
