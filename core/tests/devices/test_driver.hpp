// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <httplib.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <stilltracking/driver_messages.hpp>
#include <string>
#include <thread>
#include <variant>
#include <vector>

#include "devices/driver_server.hpp"

inline stilltracking::driver::ConnectRequest request_for(const std::string& device) {
  return {.token = "key",
          .program = "driver-sim",
          .version = "0.1.0",
          .devices = {{.key = device, .model = "sim-detector"}}};
}

// the server handles a message or the end of a connection a little later
inline bool becomes_true(const std::function<bool()>& condition) {
  constexpr int attempts = 300;
  constexpr std::chrono::milliseconds pause{10};
  for (int i = 0; i < attempts && !condition(); ++i) {
    std::this_thread::sleep_for(pause);
  }
  return condition();
}

// a driver that is connected as long as this object lives
class TestDriver {
 private:
  httplib::ws::WebSocketClient client_;
  std::string answer_;

 public:
  TestDriver(const stilltracking::devices::DriverServer& server, const std::string& first_message)
      : client_(std::format("ws://127.0.0.1:{}/drivers", server.port())) {
    client_.set_read_timeout(3);
    client_.connect();
    client_.send(first_message);
    client_.read(answer_);
  }
  TestDriver(const stilltracking::devices::DriverServer& server,
             const stilltracking::driver::ConnectRequest& request)
      : TestDriver(server,
                   stilltracking::driver::write(stilltracking::driver::DriverMessage{request})) {}

  stilltracking::driver::CoreMessage answer() const {
    return std::get<stilltracking::driver::CoreMessage>(
        stilltracking::driver::read_core_message(answer_));
  }

  // the reason of the refusal, or "accepted"
  std::string outcome() const {
    const auto message = answer();
    const auto* refused = std::get_if<stilltracking::driver::Refused>(&message);
    return refused == nullptr ? "accepted" : refused->reason;
  }

  // waits for the next message, which must be settings
  stilltracking::driver::SettingsRequest next_settings() {
    std::string text;
    client_.read(text);
    return std::get<stilltracking::driver::SettingsRequest>(
        std::get<stilltracking::driver::CoreMessage>(
            stilltracking::driver::read_core_message(text)));
  }

  void send(const stilltracking::driver::DriverMessage& message) {
    client_.send(stilltracking::driver::write(message));
  }

  void send_data(const std::vector<std::uint8_t>& message) {
    const std::string bytes(message.begin(), message.end());
    client_.send(bytes.data(), bytes.size());
  }

  // of the first stream of a device
  std::uint32_t stream_number(std::size_t device) const {
    const auto message = answer();
    return std::get<stilltracking::driver::Accepted>(message)
        .devices.at(device)
        .streams.front()
        .number;
  }

  bool closed_by_core() {
    std::string ignored;
    return client_.read(ignored) == httplib::ws::Fail;
  }
};
