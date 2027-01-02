// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include <catch2/catch_test_macros.hpp>
#include <stilltracking/driver_messages.hpp>
#include <stilltracking/setting.hpp>
#include <string>
#include <utility>
#include <variant>

#include "devices/connected_devices.hpp"
#include "devices/driver_server.hpp"
#include "project/build.hpp"
#include "project/command.hpp"
#include "project/project.hpp"
#include "project/running_project.hpp"
#include "test_driver.hpp"
#include "test_drivers.hpp"
#include "test_folder.hpp"

namespace config = stilltracking::config;
namespace devices = stilltracking::devices;
namespace driver = stilltracking::driver;
namespace project = stilltracking::project;

using stilltracking::Settings;

namespace {

project::DeviceLink link_to(const std::string& device) {
  return {.program = "driver-sim", .key = device, .stream = "detections"};
}

// one source, linked to the device SIM-0001
project::Project test_project() {
  const project::Source source = {.id = "source",
                                  .name = "Source",
                                  .model = {.program = "driver-sim", .key = "sim-detector"},
                                  .device = link_to("SIM-0001"),
                                  .settings = {{"speed", 0.0}, {"rate", 1.0}}};
  return {.id = "project",
          .name = "Test project",
          .spaces = {{.id = "space", .name = "Space", .sources = {source}}}};
}

// a core with a running project that drivers can connect to
struct Fixture {
  TestFolder folder;
  devices::ConnectedDevices connected{test_drivers()};
  project::RunningProject running{
      {.path = folder.file("project.json"),
       .project = test_project(),
       .graphs = std::get<project::Graphs>(project::build_graphs(test_project())),
       .drivers = test_drivers()},
      connected};
  devices::DriverServer server{
      {.host = "127.0.0.1", .port = 0},
      {.value = "key"},
      connected,
      [this](const driver::ConnectRequest& request) { running.send_settings(request); }};

  Fixture() {
    REQUIRE_FALSE(server.start().has_value());
  }

  void execute(const project::Change& change) {
    REQUIRE(std::holds_alternative<project::Answer>(
        running.execute({.revision = 0, .change = change}, "test")));
  }

  project::Source source() const {
    return running.project().spaces.at(0).sources.at(0);
  }
};

}  // namespace

TEST_CASE_METHOD(Fixture, "driver that connects receives all the settings of a linked source") {
  TestDriver test_driver(server, request_for("SIM-0001"));

  const auto received = test_driver.next_settings();
  CHECK(received.device == "SIM-0001");
  CHECK(received.values == Settings{{"speed", 0.0}, {"rate", 1.0}});
}

TEST_CASE_METHOD(Fixture, "driver that returns receives the setting changed while it was away") {
  {
    const TestDriver test_driver(server, request_for("SIM-0001"));
  }
  REQUIRE(becomes_true([&] { return connected.list().empty(); }));
  execute(project::ChangeSettings{.id = "source", .settings = {{"speed", 1.0}}});

  TestDriver returned(server, request_for("SIM-0001"));

  CHECK(returned.next_settings().values == Settings{{"speed", 1.0}, {"rate", 1.0}});
}

TEST_CASE_METHOD(Fixture, "connected driver receives only the setting that changes") {
  TestDriver test_driver(server, request_for("SIM-0001"));
  test_driver.next_settings();

  execute(project::ChangeSettings{.id = "source", .settings = {{"speed", 1.0}}});

  const auto received = test_driver.next_settings();
  CHECK(received.device == "SIM-0001");
  CHECK(received.values == Settings{{"speed", 1.0}});
}

TEST_CASE_METHOD(Fixture, "device that is linked receives all the settings of the source") {
  TestDriver test_driver(server, request_for("SIM-0002"));

  execute(project::LinkDevice{.id = "source", .device = link_to("SIM-0002")});

  const auto received = test_driver.next_settings();
  CHECK(received.device == "SIM-0002");
  CHECK(received.values == Settings{{"speed", 0.0}, {"rate", 1.0}});
}

TEST_CASE_METHOD(Fixture, "applied values are kept with the device and not in the project") {
  TestDriver test_driver(server, request_for("SIM-0001"));
  const auto received = test_driver.next_settings();

  // the speed is rounded, and the rate is refused
  test_driver.send(driver::SettingsResult{
      .request = received.request,
      .device = "SIM-0001",
      .applied = {{"speed", 1.0}},
      .rejected = {{.name = "rate", .reason = "not_supported", .message = "the rate is fixed"}}});

  CHECK(becomes_true([&] { return connected.list().at(0).applied == Settings{{"speed", 1.0}}; }));
  CHECK(source().settings == Settings{{"speed", 0.0}, {"rate", 1.0}});
}
