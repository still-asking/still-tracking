// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stilltracking/driver_messages.hpp>
#include <stilltracking/refusal.hpp>
#include <string>
#include <thread>

#include "config/config.hpp"
#include "config/driver_key.hpp"
#include "devices/connected_devices.hpp"

namespace httplib {
class Server;
namespace ws {
class WebSocket;
}
}  // namespace httplib

namespace stilltracking::devices {

// each connection has its own thread
class DriverServer {
 private:
  config::Address address_;
  config::DriverKey key_;
  ConnectedDevices& devices_;
  std::function<void(const driver::ConnectRequest&)> on_connected_;
  std::function<std::optional<Refusal>(std::span<const std::uint8_t>)> on_data_;
  std::unique_ptr<httplib::Server> server_;
  std::thread thread_;

  void serve(httplib::ws::WebSocket& socket);
  // the devices of the driver are in the list from here, unless it is refused
  std::variant<driver::ConnectRequest, Refusal> accept(httplib::ws::WebSocket& socket);
  std::optional<Refusal> receive(const driver::ConnectRequest& sender, const std::string& text);

 public:
  // devices must live longer than this object.
  // on_connected is called once the driver can receive settings, and before any on_data.
  // on_data receives each binary message, and refuses one that it cannot read
  DriverServer(config::Address address, config::DriverKey key, ConnectedDevices& devices,
               std::function<void(const driver::ConnectRequest&)> on_connected = {},
               std::function<std::optional<Refusal>(std::span<const std::uint8_t>)> on_data = {});
  DriverServer(const DriverServer&) = delete;
  DriverServer& operator=(const DriverServer&) = delete;
  DriverServer(DriverServer&&) = delete;
  DriverServer& operator=(DriverServer&&) = delete;
  ~DriverServer();

  // returns once drivers can connect. with port 0, the system picks a free one
  std::optional<Refusal> start();
  std::uint16_t port() const {
    return address_.port;
  }
};

}  // namespace stilltracking::devices
