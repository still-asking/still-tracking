// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "stilltracking/driver_messages.hpp"

#include <array>
#include <format>
#include <limits>
#include <stdexcept>
#include <stilltracking/json_reader.hpp>
#include <utility>

namespace stilltracking::driver {

namespace {

using json::Field;
using json::Json;
using json::read_list;
using json::read_number;
using json::read_text;
using json::read_whole_number;
using json::ReadError;
using json::require;

constexpr std::array<std::pair<std::string_view, ConnectionState>, 3> connection_states = {{
    {"connecting", ConnectionState::connecting},
    {"connected", ConnectionState::connected},
    {"disconnected", ConnectionState::disconnected},
}};

// ---- reading ----

void check_protocol(const Field& root) {
  const auto field = require(root, "protocol");
  const auto protocol = read_whole_number(field);
  if (protocol != protocol_version) {
    throw ReadError(
        {.code = "unsupported_protocol",
         .message = std::format("the other program uses protocol {}, and this one uses protocol {}",
                                protocol, protocol_version),
         .field = field.path});
  }
}

ReadError unknown_message(const Field& type, const std::string& name) {
  return ReadError({.code = "unknown_message",
                    .message = std::format("'{}' is not a known type of message", name),
                    .field = type.path});
}

Device read_device(const Field& field) {
  return Device{.key = read_text(require(field, "key")),
                .model = read_text(require(field, "model"))};
}

ConnectRequest read_connect(const Field& root) {
  // first, because the rest of another protocol may look different
  check_protocol(root);
  return ConnectRequest{.token = read_text(require(root, "token")),
                        .program = read_text(require(root, "program")),
                        .version = read_text(require(root, "version")),
                        .devices = read_list(root, "devices", read_device)};
}

RejectedSetting read_rejected(const Field& field) {
  return RejectedSetting{.name = read_text(require(field, "name")),
                         .reason = read_text(require(field, "reason")),
                         .message = read_text(require(field, "msg"))};
}

SettingsResult read_settings_result(const Field& root) {
  return SettingsResult{.request = read_whole_number(require(root, "request")),
                        .device = read_text(require(root, "device")),
                        .applied = json::read_settings(require(root, "applied")),
                        .rejected = read_list(root, "rejected", read_rejected)};
}

ConnectionState read_connection(const Field& field) {
  const std::string name = read_text(field);
  for (const auto& [known_name, state] : connection_states) {
    if (known_name == name) {
      return state;
    }
  }
  throw json::wrong_type(field, "connecting, connected or disconnected");
}

StreamHealth read_stream_health(const Field& field) {
  return StreamHealth{.key = read_text(require(field, "key")),
                      .rate = read_number(require(field, "rate")),
                      .lost = read_whole_number(require(field, "lost"))};
}

DeviceError read_error(const Field& field) {
  return DeviceError{.code = read_text(require(field, "code")),
                     .message = read_text(require(field, "msg"))};
}

Health read_health(const Field& root) {
  return Health{.device = read_text(require(root, "device")),
                .connection = read_connection(require(root, "connection")),
                .streams = read_list(root, "streams", read_stream_health),
                .errors = read_list(root, "errors", read_error)};
}

DriverMessage read_from_driver(const Field& root) {
  const auto type = require(root, "type");
  const std::string name = read_text(type);
  if (name == "connect") {
    return read_connect(root);
  }
  if (name == "settings_result") {
    return read_settings_result(root);
  }
  if (name == "health") {
    return read_health(root);
  }
  throw unknown_message(type, name);
}

std::uint32_t read_stream_number(const Field& field) {
  const auto number = read_whole_number(field);
  if (number > std::numeric_limits<std::uint32_t>::max()) {
    throw json::wrong_type(field, "a number of 32 bits");
  }
  return static_cast<std::uint32_t>(number);
}

NumberedStream read_numbered_stream(const Field& field) {
  return NumberedStream{.key = read_text(require(field, "key")),
                        .number = read_stream_number(require(field, "number"))};
}

AcceptedDevice read_accepted_device(const Field& field) {
  return AcceptedDevice{.key = read_text(require(field, "key")),
                        .streams = read_list(field, "streams", read_numbered_stream)};
}

Accepted read_accepted(const Field& root) {
  check_protocol(root);
  return Accepted{.core = read_text(require(root, "core")),
                  .devices = read_list(root, "devices", read_accepted_device)};
}

Refused read_refused(const Field& root) {
  return Refused{.reason = read_text(require(root, "reason")),
                 .message = read_text(require(root, "msg"))};
}

SettingsRequest read_settings_request(const Field& root) {
  return SettingsRequest{.request = read_whole_number(require(root, "request")),
                         .device = read_text(require(root, "device")),
                         .values = json::read_settings(require(root, "values"))};
}

CoreMessage read_from_core(const Field& root) {
  const auto type = require(root, "type");
  const std::string name = read_text(type);
  if (name == "accepted") {
    return read_accepted(root);
  }
  if (name == "refused") {
    return read_refused(root);
  }
  if (name == "settings") {
    return read_settings_request(root);
  }
  throw unknown_message(type, name);
}

// ---- writing ----

std::string_view connection_name(ConnectionState state) {
  for (const auto& [name, known_state] : connection_states) {
    if (known_state == state) {
      return name;
    }
  }
  throw std::logic_error("this state of a connection has no name");
}

// an empty list stays a list
template <typename T>
Json write_list(const std::vector<T>& items, Json (*write_one)(const T&)) {
  Json list = Json::array();
  for (const auto& item : items) {
    list.push_back(write_one(item));
  }
  return list;
}

Json write_settings(const Settings& settings) {
  Json json = Json::object();
  for (const auto& [name, value] : settings) {
    std::visit([&](const auto& known_value) { json[name] = known_value; }, value);
  }
  return json;
}

Json write_device(const Device& device) {
  return {{"key", device.key}, {"model", device.model}};
}

Json write_rejected(const RejectedSetting& setting) {
  return {{"name", setting.name}, {"reason", setting.reason}, {"msg", setting.message}};
}

Json write_stream_health(const StreamHealth& stream) {
  return {{"key", stream.key}, {"rate", stream.rate}, {"lost", stream.lost}};
}

Json write_error(const DeviceError& error) {
  return {{"code", error.code}, {"msg", error.message}};
}

Json write_numbered_stream(const NumberedStream& stream) {
  return {{"key", stream.key}, {"number", stream.number}};
}

Json write_accepted_device(const AcceptedDevice& device) {
  return {{"key", device.key}, {"streams", write_list(device.streams, write_numbered_stream)}};
}

Json to_json(const ConnectRequest& message) {
  return {{"type", "connect"},          {"protocol", protocol_version},
          {"token", message.token},     {"program", message.program},
          {"version", message.version}, {"devices", write_list(message.devices, write_device)}};
}

Json to_json(const SettingsResult& message) {
  return {{"type", "settings_result"},
          {"request", message.request},
          {"device", message.device},
          {"applied", write_settings(message.applied)},
          {"rejected", write_list(message.rejected, write_rejected)}};
}

Json to_json(const Health& message) {
  return {{"type", "health"},
          {"device", message.device},
          {"connection", connection_name(message.connection)},
          {"streams", write_list(message.streams, write_stream_health)},
          {"errors", write_list(message.errors, write_error)}};
}

Json to_json(const Accepted& message) {
  return {{"type", "accepted"},
          {"protocol", protocol_version},
          {"core", message.core},
          {"devices", write_list(message.devices, write_accepted_device)}};
}

Json to_json(const Refused& message) {
  return {{"type", "refused"}, {"reason", message.reason}, {"msg", message.message}};
}

Json to_json(const SettingsRequest& message) {
  return {{"type", "settings"},
          {"request", message.request},
          {"device", message.device},
          {"values", write_settings(message.values)}};
}

// a text that is not valid UTF-8, such as an error of a device, is repaired
std::string to_text(const Json& json) {
  return json.dump(-1, ' ', false, Json::error_handler_t::replace);
}

}  // namespace

std::string write(const DriverMessage& message) {
  return to_text(std::visit([](const auto& known) { return to_json(known); }, message));
}

std::string write(const CoreMessage& message) {
  return to_text(std::visit([](const auto& known) { return to_json(known); }, message));
}

std::variant<DriverMessage, Refusal> read_driver_message(std::string_view text) {
  return json::read_document(text, read_from_driver);
}

std::variant<CoreMessage, Refusal> read_core_message(std::string_view text) {
  return json::read_document(text, read_from_core);
}

}  // namespace stilltracking::driver
