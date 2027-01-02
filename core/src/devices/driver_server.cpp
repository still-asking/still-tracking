// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "devices/driver_server.hpp"

#include <httplib.h>

#include <chrono>
#include <format>
#include <stilltracking/driver_messages.hpp>
#include <stilltracking/log.hpp>
#include <utility>
#include <variant>
#include <vector>

#include "version.hpp"

namespace stilltracking::devices {

namespace {

constexpr logging::Logger logger = logging::Logger{"devices"};
constexpr logging::Event server_started = logging::Event{"server_started"};
constexpr logging::Event driver_connected = logging::Event{"driver_connected"};
constexpr logging::Event driver_disconnected = logging::Event{"driver_disconnected"};
constexpr logging::Event driver_refused = logging::Event{"driver_refused"};
constexpr logging::Event message_ignored = logging::Event{"message_ignored"};
constexpr logging::Event setting_refused = logging::Event{"setting_refused"};

// a check every second. after two with no answer, the third one disconnects the driver
constexpr int seconds_between_checks = 1;
constexpr int checks_without_answer = 2;

constexpr std::chrono::seconds first_message_timeout{5};

// by default the library lets two programs share a port, and a driver could reach the wrong one
void refuse_shared_port(socket_t socket) {
  httplib::set_socket_opt(socket, SOL_SOCKET, SO_REUSEADDR, 1);
}

}  // namespace

DriverServer::DriverServer(
    config::Address address, config::DriverKey key, ConnectedDevices& devices,
    std::function<void(const driver::ConnectRequest&)> on_connected,
    std::function<std::optional<Refusal>(std::span<const std::uint8_t>)> on_data)
    : address_(std::move(address)),
      key_(std::move(key)),
      devices_(devices),
      on_connected_(std::move(on_connected)),
      on_data_(std::move(on_data)),
      server_(std::make_unique<httplib::Server>()) {
  server_->set_socket_options(refuse_shared_port);
  server_->set_websocket_ping_interval(seconds_between_checks);
  server_->set_websocket_max_missed_pongs(checks_without_answer);
  server_->WebSocket("/drivers", [this](const httplib::Request& /*request*/,
                                        httplib::ws::WebSocket& socket) { serve(socket); });
}

DriverServer::~DriverServer() {
  server_->stop();
  if (thread_.joinable()) {
    thread_.join();
  }
}

std::optional<Refusal> DriverServer::start() {
  const int port = address_.port == 0
                       ? server_->bind_to_any_port(address_.host)
                       : (server_->bind_to_port(address_.host, address_.port) ? address_.port : -1);
  if (port < 0) {
    return Refusal{
        .code = "unusable_address",
        .message = std::format("address '{}:{}' is not available", address_.host, address_.port),
        .field = "/driver_address"};
  }
  address_.port = static_cast<std::uint16_t>(port);
  thread_ = std::thread([this] { server_->listen_after_bind(); });
  server_->wait_until_ready();
  logger.info(server_started, "waiting for drivers",
              {{"host", address_.host}, {"port", address_.port}});
  return std::nullopt;
}

std::variant<driver::ConnectRequest, Refusal> DriverServer::accept(httplib::ws::WebSocket& socket) {
  std::string text;
  socket.set_read_timeout(first_message_timeout);
  if (socket.read(text) != httplib::ws::Text) {
    return Refusal{.code = "no_connect_message",
                   .message = "the first message must be 'connect', as text",
                   .field = ""};
  }
  auto message = driver::read_driver_message(text);
  if (auto* refusal = std::get_if<Refusal>(&message)) {
    return std::move(*refusal);
  }
  auto* request = std::get_if<driver::ConnectRequest>(&std::get<driver::DriverMessage>(message));
  if (request == nullptr) {
    return Refusal{.code = "no_connect_message",
                   .message = "the first message must be 'connect', as text",
                   .field = "/type"};
  }
  if (request->token != key_.value) {
    return Refusal{.code = "wrong_token", .message = "invalid driver key", .field = "/token"};
  }

  auto accepted = devices_.add(*request);
  if (auto* refusal = std::get_if<Refusal>(&accepted)) {
    return std::move(*refusal);
  }
  socket.send(driver::write(driver::CoreMessage{driver::Accepted{
      .core = std::string(core_version),
      .devices = std::get<std::vector<driver::AcceptedDevice>>(std::move(accepted))}}));
  return std::move(*request);
}

std::optional<Refusal> DriverServer::receive(const driver::ConnectRequest& sender,
                                             const std::string& text) {
  const auto message = driver::read_driver_message(text);
  if (const auto* refusal = std::get_if<Refusal>(&message)) {
    return *refusal;
  }
  if (const auto* result =
          std::get_if<driver::SettingsResult>(&std::get<driver::DriverMessage>(message))) {
    devices_.save_applied({.program = sender.program, .key = result->device}, result->applied);
    for (const auto& rejected : result->rejected) {
      logger.warn(setting_refused, rejected.message,
                  {{"driver", sender.program},
                   {"device", result->device},
                   {"setting", rejected.name},
                   {"reason", rejected.reason}});
    }
  }
  if (const auto* health = std::get_if<driver::Health>(&std::get<driver::DriverMessage>(message))) {
    devices_.save_health({.program = sender.program, .key = health->device}, *health);
  }
  return std::nullopt;
}

void DriverServer::serve(httplib::ws::WebSocket& socket) {
  const auto result = accept(socket);
  if (const auto* refusal = std::get_if<Refusal>(&result)) {
    logger.warn(driver_refused, refusal->message,
                {{"code", refusal->code}, {"field", refusal->field}});
    socket.send(driver::write(driver::CoreMessage{
        driver::Refused{.reason = refusal->code, .message = refusal->message}}));
    socket.close(httplib::ws::CloseStatus::PolicyViolation);
    return;
  }

  const auto& request = std::get<driver::ConnectRequest>(result);
  logger.info(driver_connected, "driver connected",
              {{"driver", request.program},
               {"version", request.version},
               {"devices", request.devices.size()}});
  // no limit from here: the checks of the connection find a driver that no longer answers
  socket.set_read_timeout(0);
  devices_.start_sending_settings(request, [&socket](const driver::SettingsRequest& settings) {
    socket.send(driver::write(driver::CoreMessage{settings}));
  });
  if (on_connected_) {
    on_connected_(request);
  }

  bool warned = false;  // once for each connection, because a driver can send many messages
  std::string message;
  for (auto kind = socket.read(message); kind != httplib::ws::Fail; kind = socket.read(message)) {
    std::optional<Refusal> refusal;
    if (kind == httplib::ws::Text) {
      refusal = receive(request, message);
    } else if (on_data_) {
      const std::vector<std::uint8_t> bytes(message.begin(), message.end());
      refusal = on_data_(bytes);
    }
    if (refusal && !warned) {
      warned = true;
      logger.warn(
          message_ignored, refusal->message,
          {{"driver", request.program}, {"code", refusal->code}, {"field", refusal->field}});
    }
  }
  devices_.remove(request);
  logger.info(driver_disconnected, "driver disconnected", {{"driver", request.program}});
}

}  // namespace stilltracking::devices
