// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "devices/driver_server.hpp"

#include <httplib.h>

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <cstddef>
#include <format>
#include <memory>
#include <stilltracking/driver_messages.hpp>
#include <string>
#include <thread>
#include <variant>

#include "devices/connected_devices.hpp"
#include "test_drivers.hpp"

namespace config = stilltracking::config;
namespace devices = stilltracking::devices;
namespace driver = stilltracking::driver;

namespace {

driver::ConnectRequest request_for(const std::string& device) {
  return {.token = "key",
          .program = "driver-sim",
          .version = "0.1.0",
          .devices = {{.key = device, .model = "sim-detector"}}};
}

// a driver that is connected as long as this object lives
class TestDriver {
 private:
  httplib::ws::WebSocketClient client_;
  std::string answer_;

 public:
  TestDriver(const devices::DriverServer& server, const std::string& first_message)
      : client_(std::format("ws://127.0.0.1:{}/drivers", server.port())) {
    client_.connect();
    client_.send(first_message);
    client_.read(answer_);
  }
  TestDriver(const devices::DriverServer& server, const driver::ConnectRequest& request)
      : TestDriver(server, driver::write(driver::DriverMessage{request})) {}

  driver::CoreMessage answer() const {
    return std::get<driver::CoreMessage>(driver::read_core_message(answer_));
  }

  // the reason of the refusal, or "accepted"
  std::string outcome() const {
    const auto message = answer();
    const auto* refused = std::get_if<driver::Refused>(&message);
    return refused == nullptr ? "accepted" : refused->reason;
  }

  bool closed_by_core() {
    std::string ignored;
    return client_.read(ignored) == httplib::ws::Fail;
  }
};

struct Fixture {
  devices::ConnectedDevices connected{test_drivers()};
  std::unique_ptr<devices::DriverServer> server =
      std::make_unique<devices::DriverServer>(config::Address{.host = "127.0.0.1", .port = 0},
                                              config::DriverKey{.value = "key"}, connected);

  Fixture() {
    REQUIRE_FALSE(server->start().has_value());
  }

  // the server sees the end of a connection a little later
  bool has_devices(std::size_t count) const {
    constexpr int attempts = 300;
    constexpr std::chrono::milliseconds pause{10};
    for (int i = 0; i < attempts && connected.list().size() != count; ++i) {
      std::this_thread::sleep_for(pause);
    }
    return connected.list().size() == count;
  }
};

}  // namespace

TEST_CASE_METHOD(Fixture, "driver with the right key is accepted and its devices are listed") {
  const TestDriver test_driver(*server, request_for("SIM-0001"));

  const auto answer = test_driver.answer();
  const auto* accepted = std::get_if<driver::Accepted>(&answer);
  REQUIRE(accepted != nullptr);
  REQUIRE(accepted->devices.size() == 1);
  CHECK(accepted->devices.front().key == "SIM-0001");
  REQUIRE(connected.list().size() == 1);
  const auto device = connected.list().front();
  CHECK(device.program == "driver-sim");
  CHECK(device.key == "SIM-0001");
  CHECK(device.model == "sim-detector");
  CHECK(device.streams == accepted->devices.front().streams);
}

TEST_CASE_METHOD(Fixture, "streams of two drivers have different numbers") {
  const TestDriver first(*server, request_for("SIM-0001"));
  const TestDriver second(*server, request_for("SIM-0002"));

  const auto list = connected.list();
  REQUIRE(list.size() == 2);
  CHECK(list.front().streams.front().number != list.back().streams.front().number);
}

TEST_CASE_METHOD(Fixture, "refused driver gets the reason and changes nothing") {
  const TestDriver valid(*server, request_for("SIM-0001"));

  auto request = request_for("SIM-0002");
  request.token = "other";
  CHECK(TestDriver(*server, request).outcome() == "wrong_token");
  request = request_for("SIM-0002");
  request.program = "unknown";
  CHECK(TestDriver(*server, request).outcome() == "unknown_driver");
  // the first device is right and the second is wrong
  request = request_for("SIM-0002");
  request.devices.push_back({.key = "SIM-0003", .model = "unknown"});
  CHECK(TestDriver(*server, request).outcome() == "unknown_model");
  CHECK(TestDriver(*server, request_for("SIM-0001")).outcome() == "already_connected");

  CHECK(connected.list().size() == 1);
}

TEST_CASE_METHOD(Fixture, "first message that is not a valid connect is refused and closed") {
  TestDriver broken(*server, "not a message");
  CHECK(broken.outcome() == "invalid_json");
  CHECK(broken.closed_by_core());

  TestDriver other(*server, driver::write(driver::DriverMessage{driver::Health{.device = "SIM"}}));
  CHECK(other.outcome() == "no_connect_message");
  CHECK(other.closed_by_core());
}

TEST_CASE_METHOD(Fixture, "devices leave the list with their driver and come back with it") {
  {
    const TestDriver test_driver(*server, request_for("SIM-0001"));
    CHECK(connected.list().size() == 1);
  }
  CHECK(has_devices(0));

  const TestDriver returned(*server, request_for("SIM-0001"));
  CHECK(returned.outcome() == "accepted");
  CHECK(connected.list().size() == 1);
}

TEST_CASE_METHOD(Fixture, "server stops while a driver is connected") {
  TestDriver test_driver(*server, request_for("SIM-0001"));
  std::thread reader([&] { CHECK(test_driver.closed_by_core()); });

  const auto start = std::chrono::steady_clock::now();
  server.reset();
  reader.join();

  CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(2));
  CHECK(connected.list().empty());
}
