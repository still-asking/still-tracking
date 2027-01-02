// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <cstdint>
#include <stilltracking/refusal.hpp>
#include <stilltracking/setting.hpp>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace stilltracking::driver {

// increases when a change breaks the older programs
constexpr std::uint64_t protocol_version = 1;

// ---- from a driver to the core ----

struct Device {
  std::string key;  // stable, in practice the serial number
  std::string model;

  bool operator==(const Device&) const = default;
};

// the first message of a connection
struct ConnectRequest {
  std::string token;  // the driver key
  std::string program;
  std::string version;
  std::vector<Device> devices = {};

  bool operator==(const ConnectRequest&) const = default;
};

struct RejectedSetting {
  std::string name;
  std::string reason;
  std::string message;

  bool operator==(const RejectedSetting&) const = default;
};

struct SettingsResult {
  std::uint64_t request = 0;
  std::string device;
  Settings applied = {};  // the values really in use, because a device can round them
  std::vector<RejectedSetting> rejected = {};

  bool operator==(const SettingsResult&) const = default;
};

enum class ConnectionState { connecting, connected, disconnected };

struct StreamHealth {
  std::string key;
  double rate = 0;         // messages per second
  std::uint64_t lost = 0;  // since the start of the connection

  bool operator==(const StreamHealth&) const = default;
};

struct DeviceError {
  std::string code;
  std::string message;

  bool operator==(const DeviceError&) const = default;
};

struct Health {
  std::string device;
  ConnectionState connection = ConnectionState::connecting;
  std::vector<StreamHealth> streams = {};
  std::vector<DeviceError> errors = {};  // the current ones. empty when all is well

  bool operator==(const Health&) const = default;
};

using DriverMessage = std::variant<ConnectRequest, SettingsResult, Health>;

// ---- from the core to a driver ----

struct NumberedStream {
  std::string key;
  std::uint32_t number = 0;  // goes in the envelope of each binary message

  bool operator==(const NumberedStream&) const = default;
};

struct AcceptedDevice {
  std::string key;
  std::vector<NumberedStream> streams = {};

  bool operator==(const AcceptedDevice&) const = default;
};

struct Accepted {
  std::string core;  // its version
  std::vector<AcceptedDevice> devices = {};

  bool operator==(const Accepted&) const = default;
};

struct Refused {
  std::string reason;
  std::string message;

  bool operator==(const Refused&) const = default;
};

struct SettingsRequest {
  std::uint64_t request = 0;  // the result has the same number
  std::string device;
  Settings values = {};

  bool operator==(const SettingsRequest&) const = default;
};

using CoreMessage = std::variant<Accepted, Refused, SettingsRequest>;

std::string write(const DriverMessage& message);
std::string write(const CoreMessage& message);

std::variant<DriverMessage, Refusal> read_driver_message(std::string_view text);
std::variant<CoreMessage, Refusal> read_core_message(std::string_view text);

}  // namespace stilltracking::driver
