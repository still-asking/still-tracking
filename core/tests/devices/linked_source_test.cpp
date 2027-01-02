// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cstdint>
#include <memory>
#include <mutex>
#include <numbers>
#include <span>
#include <stilltracking/driver_messages.hpp>
#include <stilltracking/messages.hpp>
#include <stilltracking/setting.hpp>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "devices/connected_devices.hpp"
#include "devices/driver_server.hpp"
#include "graph/graph.hpp"
#include "graph/message.hpp"
#include "graph/operator.hpp"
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
namespace graph = stilltracking::graph;
namespace messages = stilltracking::messages;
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

// keeps the messages it receives
class Receiver : public graph::Operator {
 private:
  std::mutex mutex_;
  std::vector<graph::MessagePtr> messages_;

 public:
  std::vector<graph::Result> on_data(std::string_view /*input*/,
                                     const graph::MessagePtr& message) override {
    const std::scoped_lock lock(mutex_);
    messages_.push_back(message);
    return {};
  }

  std::vector<graph::MessagePtr> messages() {
    const std::scoped_lock lock(mutex_);
    return messages_;
  }
};

project::Graphs graphs_with(const std::shared_ptr<Receiver>& receiver) {
  auto graphs = std::get<project::Graphs>(project::build_graphs(test_project()));
  auto& graph = graphs.at("space");
  graph.add(
      "receiver",
      graph::Node{.description = {.type = "receiver",
                                  .inputs = {{.name = "in", .type = graph::DataType::detections}}},
                  .instance = receiver});
  graph.connect({.from = "source", .output = "detections", .to = "receiver", .input = "in"});
  return graphs;
}

messages::DetectionData test_detection() {
  const messages::Vec3 position{1, 0, 0};
  const messages::Covariance covariance{1, 2, 3, 4, 5, 6};
  return {.position = position, .covariance = covariance};
}

// moved, and turned by a quarter around the vertical axis: x becomes y, and y becomes -x
constexpr project::Pose pose{.position = {1, 2, 3},
                             .rotation = {0, 0, std::numbers::sqrt2 / 2, std::numbers::sqrt2 / 2}};

std::vector<std::uint8_t> data_at(std::int64_t time, std::uint32_t stream) {
  return messages::build_detections(
      {.stream = stream, .sequence = 0, .time = time},
      {.source = "SIM-0001", .coordinate_system = "SIM-0001", .detections = {test_detection()}});
}

driver::Health connected_health(const std::string& device) {
  return {.device = device, .connection = driver::ConnectionState::connected};
}

// a core with a running project that drivers can connect to
struct Fixture {
  TestFolder folder;
  std::shared_ptr<Receiver> receiver = std::make_shared<Receiver>();
  devices::ConnectedDevices connected{test_drivers()};
  project::RunningProject running{{.path = folder.file("project.json"),
                                   .project = test_project(),
                                   .graphs = graphs_with(receiver),
                                   .drivers = test_drivers()},
                                  connected};
  devices::DriverServer server{
      {.host = "127.0.0.1", .port = 0},
      {.value = "key"},
      connected,
      [this](const driver::ConnectRequest& request) { running.on_driver_connected(request); },
      [this](std::span<const std::uint8_t> message) { return running.on_driver_data(message); }};

  double answers = 0;

  Fixture() {
    REQUIRE_FALSE(server.start().has_value());
  }

  project::Answer execute(const project::Change& change) {
    const auto result = running.execute({.revision = 0, .change = change}, "test");
    REQUIRE(std::holds_alternative<project::Answer>(result));
    return std::get<project::Answer>(result);
  }

  bool becomes(const std::string& id, project::SourceState state) {
    return becomes_true([&] { return running.source_states().at(id) == state; });
  }

  // the messages of a driver are read in order, so the ones before this answer are read too
  void wait_until_read(TestDriver& test_driver) {
    ++answers;
    test_driver.send(driver::SettingsResult{.device = "SIM-0001", .applied = {{"speed", answers}}});
    REQUIRE(becomes_true(
        [&] { return connected.list().at(0).applied == Settings{{"speed", answers}}; }));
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

TEST_CASE_METHOD(Fixture, "detection enters the graph in the coordinates of the space") {
  execute(project::PlaceSource{.id = "source", .pose = pose});
  TestDriver test_driver(server, request_for("SIM-0001"));

  constexpr std::int64_t time = 1'000;
  test_driver.send_data(data_at(time, test_driver.stream_number(0)));

  REQUIRE(becomes_true([&] { return receiver->messages().size() == 1; }));
  const auto message = receiver->messages().front();
  CHECK(message->time == time);
  const auto data = std::get<messages::DetectionsData>(message->data);
  CHECK(data.source == "source");
  CHECK(data.coordinate_system == "space");
  REQUIRE(data.detections.size() == 1);

  const auto [position, covariance] = data.detections.front();
  constexpr float tolerance = 0.0001F;
  const auto is = [&](float value) { return Catch::Matchers::WithinAbs(value, tolerance); };
  CHECK_THAT(position.x(), is(1));
  CHECK_THAT(position.y(), is(3));
  CHECK_THAT(position.z(), is(3));
  const auto before = test_detection().covariance;
  CHECK_THAT(covariance.xx(), is(before.yy()));
  CHECK_THAT(covariance.xy(), is(-before.xy()));
  CHECK_THAT(covariance.xz(), is(-before.yz()));
  CHECK_THAT(covariance.yy(), is(before.xx()));
  CHECK_THAT(covariance.yz(), is(before.xz()));
  CHECK_THAT(covariance.zz(), is(before.zz()));
}

TEST_CASE_METHOD(Fixture, "data that cannot be used is ignored and the driver stays connected") {
  auto request = request_for("SIM-0001");
  request.devices.push_back({.key = "SIM-0002", .model = "sim-detector"});
  TestDriver test_driver(server, request);
  const auto linked = test_driver.stream_number(0);
  const auto not_linked = test_driver.stream_number(1);

  // the source is not placed yet
  test_driver.send_data(data_at(1, linked));
  wait_until_read(test_driver);
  execute(project::PlaceSource{.id = "source", .pose = pose});

  test_driver.send_data(data_at(1, not_linked));
  auto broken = data_at(1, linked);
  broken.resize(broken.size() / 2);
  test_driver.send_data(broken);
  test_driver.send_data({1, 2, 3});
  test_driver.send_data(data_at(2, linked));

  REQUIRE(becomes_true([&] { return !receiver->messages().empty(); }));
  wait_until_read(test_driver);
  REQUIRE(receiver->messages().size() == 1);
  CHECK(receiver->messages().front()->time == 2);
}

TEST_CASE_METHOD(Fixture, "source follows its driver while another source keeps sending") {
  using enum project::SourceState;
  execute(project::PlaceSource{.id = "source", .pose = pose});
  TestDriver first(server, request_for("SIM-0001"));
  const auto stream = first.stream_number(0);

  const auto other =
      execute(project::AddSource{.space = "space",
                                 .name = "Other source",
                                 .model = {.program = "driver-sim", .key = "sim-detector"},
                                 .canvas = {}})
          .created_id;
  execute(project::PlaceSource{.id = other, .pose = pose});
  {
    TestDriver second(server, request_for("SIM-0002"));
    execute(project::LinkDevice{.id = other, .device = link_to("SIM-0002")});
    CHECK(running.source_states().at(other) == offline);
    second.send(connected_health("SIM-0002"));
    CHECK(becomes(other, online));
    first.send_data(data_at(1, stream));
    CHECK(becomes_true([&] { return receiver->messages().size() == 1; }));
  }

  CHECK(becomes(other, offline));
  first.send_data(data_at(2, stream));
  CHECK(becomes_true([&] { return receiver->messages().size() == 2; }));
}

TEST_CASE_METHOD(Fixture, "source with no device or no position says so") {
  using enum project::SourceState;
  TestDriver test_driver(server, request_for("SIM-0001"));
  test_driver.send(connected_health("SIM-0001"));
  CHECK(becomes("source", not_placed));

  execute(project::UnlinkDevice{.id = "source"});
  CHECK(running.source_states().at("source") == no_device);
}
