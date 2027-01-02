// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "connection.hpp"

#include <httplib.h>

#include <algorithm>
#include <chrono>
#include <format>
#include <fstream>
#include <random>
#include <stilltracking/driver_messages.hpp>
#include <stilltracking/log.hpp>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "simulated_device.hpp"

namespace stilltracking::drivers::sim {

namespace {

using Clock = std::chrono::steady_clock;

constexpr logging::Logger logger = logging::Logger{"connection"};
constexpr logging::Event core_connected = logging::Event{"core_connected"};
constexpr logging::Event core_disconnected = logging::Event{"core_disconnected"};
constexpr logging::Event message_ignored = logging::Event{"message_ignored"};

constexpr int seconds_between_checks = 1;
constexpr int checks_without_answer = 2;

constexpr std::chrono::seconds connect_timeout{3};
constexpr std::chrono::seconds health_period{1};
constexpr std::chrono::milliseconds shortest_wait{1};  // zero would wait forever

// the answer to the connect message. reads the key each time, because the core can create it after
// this program has started
std::variant<driver::Accepted, Refusal> connect(httplib::ws::WebSocketClient& client,
                                                const Config& config) {
  driver::ConnectRequest request{
      .token = "", .program = "driver-sim", .version = "0.1.0", .devices = {}};
  if (!(std::ifstream(config.driver_key) >> request.token)) {
    return Refusal{.code = "no_driver_key",
                   .message = std::format("file '{}' has no key", config.driver_key.string()),
                   .field = ""};
  }
  for (const auto& device : config.devices) {
    request.devices.push_back({.key = device, .model = "sim-detector"});
  }

  if (!client.connect()) {
    return Refusal{
        .code = "core_not_found",
        .message = std::format("no core answers at '{}:{}'", config.core.host, config.core.port),
        .field = ""};
  }
  client.send(driver::write(driver::DriverMessage{std::move(request)}));
  std::string text;
  if (client.read(text) != httplib::ws::Text) {
    return Refusal{
        .code = "no_answer", .message = "the core did not answer to 'connect'", .field = ""};
  }
  auto message = driver::read_core_message(text);
  if (auto* refusal = std::get_if<Refusal>(&message)) {
    return std::move(*refusal);
  }
  auto& answer = std::get<driver::CoreMessage>(message);
  if (auto* refused = std::get_if<driver::Refused>(&answer)) {
    return Refusal{.code = refused->reason, .message = refused->message, .field = ""};
  }
  if (auto* accepted = std::get_if<driver::Accepted>(&answer)) {
    return std::move(*accepted);
  }
  return Refusal{.code = "no_answer",
                 .message = "the first message of the core must be 'accepted' or 'refused'",
                 .field = "/type"};
}

std::vector<SimulatedDevice> create_devices(const driver::Accepted& accepted) {
  std::vector<SimulatedDevice> devices;
  for (const auto& device : accepted.devices) {
    for (const auto& stream : device.streams) {
      if (stream.key == "detections") {
        devices.emplace_back(device.key, stream.number, Clock::now());
      }
    }
  }
  return devices;
}

void receive(httplib::ws::WebSocketClient& client, std::vector<SimulatedDevice>& devices,
             const std::string& text) {
  const auto message = driver::read_core_message(text);
  if (const auto* refusal = std::get_if<Refusal>(&message)) {
    logger.warn(message_ignored, refusal->message,
                {{"code", refusal->code}, {"field", refusal->field}});
    return;
  }
  const auto* request =
      std::get_if<driver::SettingsRequest>(&std::get<driver::CoreMessage>(message));
  if (request == nullptr) {
    return;
  }
  const auto device = std::ranges::find(devices, request->device, &SimulatedDevice::key);
  if (device != devices.end()) {
    client.send(driver::write(driver::DriverMessage{device->apply(*request, Clock::now())}));
  }
}

}  // namespace

std::optional<Refusal> run_connection(const Config& config, const std::atomic<bool>& stop) {
  httplib::ws::WebSocketClient client(
      std::format("ws://{}:{}/drivers", config.core.host, config.core.port));
  client.set_connection_timeout(connect_timeout);
  client.set_read_timeout(connect_timeout);
  client.set_websocket_ping_interval(seconds_between_checks);
  client.set_websocket_max_missed_pongs(checks_without_answer);
  client.set_tcp_nodelay(true);

  const auto answer = connect(client, config);
  if (const auto* refusal = std::get_if<Refusal>(&answer)) {
    return *refusal;
  }
  const auto& accepted = std::get<driver::Accepted>(answer);
  logger.info(core_connected, "connected to the core",
              {{"core_version", accepted.core}, {"devices", accepted.devices.size()}});

  auto devices = create_devices(accepted);
  std::mt19937_64 random{std::random_device{}()};
  auto next_health = Clock::now();
  while (!stop) {
    // sends what is due, then listens until the next time there is something to send
    const auto now = Clock::now();
    if (now >= next_health) {
      for (auto& device : devices) {
        client.send(driver::write(driver::DriverMessage{device.health(now)}));
      }
      next_health = now + health_period;
    }
    auto next = next_health;
    for (auto& device : devices) {
      if (now >= device.next_detection()) {
        const auto message = device.detect(now, random);
        const std::string bytes(message.begin(), message.end());
        client.send(bytes.data(), bytes.size());
      }
      next = std::min(next, device.next_detection());
    }

    client.set_read_timeout(std::max<Clock::duration>(next - Clock::now(), shortest_wait));
    std::string text;
    const auto kind = client.read(text);
    if (kind == httplib::ws::Fail) {
      logger.warn(core_disconnected, "connection to the core lost");
      return std::nullopt;
    }
    if (kind == httplib::ws::Text) {
      receive(client, devices, text);
    }
  }
  client.close();
  return std::nullopt;
}

}  // namespace stilltracking::drivers::sim
