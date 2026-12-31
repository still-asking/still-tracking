// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "project/running_project.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <future>
#include <memory>
#include <nlohmann/json.hpp>
#include <stilltracking/driver_messages.hpp>
#include <stilltracking/log.hpp>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

#include "devices/connected_devices.hpp"
#include "graph/graph.hpp"
#include "graph/message.hpp"
#include "graph/operator.hpp"
#include "graph/refusal.hpp"
#include "graph/setting.hpp"
#include "project/build.hpp"
#include "project/command.hpp"
#include "project/project.hpp"
#include "project/project_json.hpp"
#include "stilltracking/messages.hpp"
#include "test_drivers.hpp"
#include "test_folder.hpp"

namespace devices = stilltracking::devices;
namespace driver = stilltracking::driver;
namespace graph = stilltracking::graph;
namespace logging = stilltracking::logging;
namespace messages = stilltracking::messages;
namespace project = stilltracking::project;

namespace {

// a source linked to a device and connected to the operator "first", and an operator "second" that
// is not connected
project::Project test_project() {
  const project::Source source = {
      .id = "source",
      .name = "Source",
      .model = {.program = "driver-sim", .key = "sim-detector"},
      .device =
          project::DeviceLink{.program = "driver-sim", .key = "SIM-0001", .stream = "detections"},
      .settings = {{"speed", 0.0}, {"rate", 1.0}}};
  const graph::Settings settings = {{"x", 0.0}, {"y", 0.0}, {"z", 0.0}};
  const project::Operator first = {
      .id = "first", .name = "First", .type = "translate", .settings = settings};
  const project::Operator second = {
      .id = "second", .name = "Second", .type = "translate", .settings = settings};

  return project::Project{.id = "project",
                          .name = "Test project",
                          .spaces = {{.id = "space",
                                      .name = "Space",
                                      .sources = {source},
                                      .operators = {first, second},
                                      .connections = {{.from = "source", .to = "first"}}}}};
}

project::Graphs graphs_of(const project::Project& to_build) {
  return std::get<project::Graphs>(project::build_graphs(to_build));
}

constexpr project::CanvasPosition canvas{.x = 320, .y = 140};

// half a turn around the vertical axis
constexpr project::Pose pose{.position = {1, 2, 3}, .rotation = {0, 0, 1, 0}};

project::DeviceLink link_to(const std::string& device) {
  return {.program = "driver-sim", .key = device, .stream = "detections"};
}

// a running project, and what the commands of a test need to read
struct Fixture {
  TestFolder folder;
  std::filesystem::path path = folder.file("project.json");
  std::vector<std::uint64_t> notified;
  project::DeviceModel detector{.program = "driver-sim", .key = "sim-detector"};
  driver::ConnectRequest connect{.token = "key",
                                 .program = "driver-sim",
                                 .version = "0.1.0",
                                 .devices = {{.key = "SIM-0001", .model = "sim-detector"},
                                             {.key = "SIM-0002", .model = "sim-detector"},
                                             {.key = "SIM-0003", .model = "slow-detector"},
                                             {.key = "SIM-0004", .model = "sim-both"}}};
  devices::ConnectedDevices connected{test_drivers()};
  project::RunningProject running{
      {.path = path,
       .project = test_project(),
       .graphs = graphs_of(test_project()),
       .drivers = test_drivers()},
      connected,
      [this](const project::Project& changed) { notified.push_back(changed.revision); }};

  Fixture() {
    REQUIRE(std::holds_alternative<std::vector<driver::AcceptedDevice>>(connected.add(connect)));
  }

  std::string add_source(const std::string& model) {
    return accepted(project::AddSource{.space = "space",
                                       .name = "Added",
                                       .model = {.program = "driver-sim", .key = model},
                                       .canvas = canvas})
        .created_id;
  }

  project::Answer accepted(const project::Change& change) {
    const auto result = running.execute({.revision = 0, .change = change}, "test");
    if (const auto* refusal = std::get_if<graph::Refusal>(&result)) {
      FAIL(refusal->message);
    }
    return std::get<project::Answer>(result);
  }

  // the code of the refusal and the field at fault
  std::string refused(const project::Change& change) {
    const auto result = running.execute({.revision = 0, .change = change}, "test");
    const auto* refusal = std::get_if<graph::Refusal>(&result);
    return refusal == nullptr ? "accepted" : refusal->code + " " + refusal->field;
  }

  project::Space space() const {
    return running.project().spaces.at(0);
  }
};

// gives the x of the first detection it receives to the test
class Receiver : public graph::Operator {
 private:
  std::promise<float> x_;

 public:
  explicit Receiver(std::promise<float> x) : x_(std::move(x)) {}

  std::vector<graph::Result> on_data(std::string_view /*input*/,
                                     const graph::MessagePtr& message) override {
    x_.set_value(std::get<messages::DetectionsData>(message->data).detections.front().position.x());
    return {};
  }
};

graph::Result detection_at_zero() {
  const messages::DetectionData detection{.position = messages::Vec3{0, 0, 0},
                                          .covariance = messages::Covariance{0, 0, 0, 0, 0, 0}};
  return {.output = "detections",
          .message = std::make_shared<const graph::Message>(graph::Message{
              .data = messages::DetectionsData{
                  .source = "source", .coordinate_system = "space", .detections = {detection}}})};
}

}  // namespace

TEST_CASE_METHOD(Fixture, "add operator gives its identifier and saves its default settings") {
  const auto answer = accepted(project::AddOperator{
      .space = "space", .type = "translate", .name = "Third", .canvas = canvas});

  CHECK(answer.revision == 1);
  REQUIRE(space().operators.size() == 3);
  const auto added = space().operators.back();
  CHECK(added.id == answer.created_id);
  CHECK_FALSE(added.id.empty());
  CHECK(added.name == "Third");
  CHECK(added.type == "translate");
  CHECK(added.canvas == canvas);
  CHECK(added.settings == graph::Settings{{"x", 0.0}, {"y", 0.0}, {"z", 0.0}});
}

TEST_CASE_METHOD(Fixture, "add source gives its identifier and saves its default settings") {
  const auto answer = accepted(
      project::AddSource{.space = "space", .name = "Added", .model = detector, .canvas = canvas});

  CHECK(answer.revision == 1);
  REQUIRE(space().sources.size() == 2);
  const auto added = space().sources.back();
  CHECK(added.id == answer.created_id);
  CHECK_FALSE(added.id.empty());
  CHECK(added.name == "Added");
  CHECK(added.model.key == "sim-detector");
  CHECK(added.canvas == canvas);
  CHECK(added.settings == graph::Settings{{"speed", 0.0}, {"rate", 1.0}});
  CHECK_FALSE(added.pose.has_value());
}

TEST_CASE_METHOD(Fixture, "added source can be connected") {
  const auto id =
      accepted(project::AddSource{
                   .space = "space", .name = "Added", .model = detector, .canvas = canvas})
          .created_id;

  CHECK(accepted(project::Connect{{.from = id, .to = "second"}}).revision == 2);
  CHECK(space().connections.back().from == id);
}

TEST_CASE_METHOD(Fixture, "place source saves its position") {
  CHECK(accepted(project::PlaceSource{.id = "source", .pose = pose}).revision == 1);

  const auto saved = space().sources.at(0).pose.value_or(project::Pose{});
  CHECK(saved.position == pose.position);
  CHECK(saved.rotation == pose.rotation);
}

TEST_CASE_METHOD(Fixture, "change model removes the device and keeps what still fits") {
  accepted(project::PlaceSource{.id = "source", .pose = pose});

  detector.key = "slow-detector";
  CHECK(accepted(project::ChangeModel{.id = "source", .model = detector}).revision == 2);

  const auto source = space().sources.at(0);
  CHECK(source.model.key == "slow-detector");
  CHECK_FALSE(source.device.has_value());
  CHECK(source.pose.value_or(project::Pose{}).position == pose.position);
  CHECK(space().connections.size() == 1);
  // the speed is kept, the rate no longer fits, and the size is new
  CHECK(source.settings == graph::Settings{{"speed", 0.0}, {"rate", 0.0}, {"size", 1.0}});
}

TEST_CASE_METHOD(Fixture, "link device saves the link of a source that has none") {
  const auto id = add_source("sim-detector");

  CHECK(accepted(project::LinkDevice{.id = id, .device = link_to("SIM-0002")}).revision == 2);
  CHECK(space().sources.back().device == link_to("SIM-0002"));
}

TEST_CASE_METHOD(Fixture, "link device replaces the device of the source") {
  CHECK(accepted(project::LinkDevice{.id = "source", .device = link_to("SIM-0002")}).revision == 1);
  CHECK(space().sources.at(0).device == link_to("SIM-0002"));

  // the first device is free again
  accepted(project::LinkDevice{.id = add_source("sim-detector"), .device = link_to("SIM-0001")});
}

TEST_CASE_METHOD(Fixture, "unlink device removes only the link") {
  auto expected = space().sources.at(0);
  expected.device.reset();

  CHECK(accepted(project::UnlinkDevice{.id = "source"}).revision == 1);
  CHECK(project::write_source(space().sources.at(0)) == project::write_source(expected));
  CHECK(space().connections.size() == 1);
}

TEST_CASE_METHOD(Fixture, "link stays when the driver disconnects") {
  accepted(project::LinkDevice{.id = "source", .device = link_to("SIM-0002")});

  connected.remove(connect);

  CHECK(space().sources.at(0).device == link_to("SIM-0002"));
}

TEST_CASE_METHOD(Fixture, "rename node changes the name of an operator or a source") {
  CHECK(accepted(project::RenameNode{.id = "first", .name = "Renamed"}).revision == 1);
  CHECK(accepted(project::RenameNode{.id = "source", .name = "Renamed too"}).revision == 2);

  CHECK(space().operators.at(0).name == "Renamed");
  CHECK(space().sources.at(0).name == "Renamed too");
}

TEST_CASE_METHOD(Fixture, "remove node of an operator also removes its connections") {
  CHECK(accepted(project::RemoveNode{.id = "first"}).revision == 1);

  REQUIRE(space().operators.size() == 1);
  CHECK(space().operators.front().id == "second");
  CHECK(space().connections.empty());
}

TEST_CASE_METHOD(Fixture, "remove node of a source also removes its connections") {
  CHECK(accepted(project::RemoveNode{.id = "source"}).revision == 1);

  CHECK(space().sources.empty());
  CHECK(space().operators.size() == 2);
  CHECK(space().connections.empty());
}

TEST_CASE_METHOD(Fixture, "changed setting of a source is saved and the others are kept") {
  CHECK(accepted(project::ChangeSettings{.id = "source", .settings = {{"speed", 1.0}}}).revision ==
        1);
  CHECK(space().sources.at(0).settings == graph::Settings{{"speed", 1.0}, {"rate", 1.0}});
}

TEST_CASE_METHOD(Fixture, "connect adds the connection") {
  CHECK(accepted(project::Connect{{.from = "first", .to = "second"}}).revision == 1);

  REQUIRE(space().connections.size() == 2);
  CHECK(space().connections.back().from == "first");
  CHECK(space().connections.back().to == "second");
}

TEST_CASE_METHOD(Fixture, "disconnect with the names left out removes the right connection") {
  accepted(project::Connect{
      {.from = "first", .output = "detections", .to = "second", .input = "detections"}});

  CHECK(accepted(project::Disconnect{{.from = "first", .to = "second"}}).revision == 2);
  REQUIRE(space().connections.size() == 1);
  CHECK(space().connections.front().from == "source");
}

TEST_CASE_METHOD(Fixture, "rename project changes its name") {
  CHECK(accepted(project::RenameProject{.name = "Renamed"}).revision == 1);
  CHECK(running.project().name == "Renamed");
}

TEST_CASE_METHOD(Fixture, "move node changes the position of an operator or a source") {
  CHECK(accepted(project::MoveNode{.id = "first", .canvas = canvas}).revision == 1);
  CHECK(accepted(project::MoveNode{.id = "source", .canvas = canvas}).revision == 2);

  CHECK(space().operators.at(0).canvas == canvas);
  CHECK(space().sources.at(0).canvas == canvas);
  CHECK(space().operators.at(1).canvas == project::CanvasPosition{});
}

TEST_CASE("changed setting is used for the next detection") {
  auto graphs = graphs_of(test_project());
  std::promise<float> x;
  auto received = x.get_future();
  auto& graph = graphs.at("space");
  graph.add(
      "receiver",
      graph::Node{.description = {.type = "receiver",
                                  .inputs = {{.name = "in", .type = graph::DataType::detections}}},
                  .instance = std::make_shared<Receiver>(std::move(x))});
  graph.connect({.from = "first", .output = "detections", .to = "receiver", .input = "in"});
  const TestFolder folder;
  const devices::ConnectedDevices connected{test_drivers()};
  project::RunningProject running(
      {.path = folder.file("project.json"), .project = test_project(), .graphs = std::move(graphs)},
      connected);

  const auto result = running.execute(
      {.revision = 0, .change = project::ChangeSettings{.id = "first", .settings = {{"x", 1.0}}}},
      "test");
  running.send("source", detection_at_zero(), "space");

  REQUIRE(std::holds_alternative<project::Answer>(result));
  REQUIRE(received.wait_for(std::chrono::seconds(3)) == std::future_status::ready);
  CHECK(received.get() == 1);
  CHECK(running.project().spaces.at(0).operators.at(0).settings ==
        graph::Settings{{"x", 1.0}, {"y", 0.0}, {"z", 0.0}});
}

TEST_CASE_METHOD(Fixture, "refused command gives the reason and changes nothing") {
  accepted(project::Connect{{.from = "first", .to = "second"}});
  const std::string before = project::write(running.project());
  const auto notified_before = notified;

  CHECK(refused(project::AddOperator{
            .space = "space", .type = "unknown", .name = "Third", .canvas = canvas}) ==
        "unknown_operator_type type");
  CHECK(refused(project::AddOperator{
            .space = "unknown", .type = "translate", .name = "Third", .canvas = canvas}) ==
        "unknown_space space");
  CHECK(refused(project::RenameNode{.id = "unknown", .name = "Renamed"}) == "unknown_operator id");
  CHECK(refused(project::RemoveNode{.id = "unknown"}) == "unknown_operator id");
  CHECK(refused(project::MoveNode{.id = "unknown", .canvas = canvas}) == "unknown_operator id");
  // one value is right and the other is wrong
  CHECK(refused(project::ChangeSettings{.id = "first", .settings = {{"x", 1.0}, {"y", true}}}) ==
        "wrong_type y");
  CHECK(refused(project::Connect{{.from = "unknown", .to = "second"}}) == "unknown_operator from");
  // this one would close a loop
  CHECK(refused(project::Connect{{.from = "second", .to = "first"}}) == "loop ");
  CHECK(refused(project::Disconnect{{.from = "source", .to = "second"}}) == "unknown_connection ");

  CHECK(project::write(running.project()) == before);
  CHECK(read_text(path) == before);
  CHECK(notified == notified_before);
}

TEST_CASE_METHOD(Fixture, "refused command on a source gives the reason and changes nothing") {
  const std::string before = project::write(running.project());

  const project::AddSource valid{
      .space = "space", .name = "Added", .model = detector, .canvas = canvas};
  auto change = valid;
  change.space = "unknown";
  CHECK(refused(change) == "unknown_space space");
  change = valid;
  change.model.program = "unknown";
  CHECK(refused(change) == "unknown_driver model/program");
  change = valid;
  change.model.key = "unknown";
  CHECK(refused(change) == "unknown_model model/key");
  change = valid;
  change.type = graph::DataType::targets;
  CHECK(refused(change) == "unknown_stream type");

  CHECK(refused(project::ChangeSettings{.id = "source", .settings = {{"speed", true}}}) ==
        "wrong_type speed");
  CHECK(refused(project::PlaceSource{.id = "source", .pose = {.rotation = {0, 0, 0, 2}}}) ==
        "invalid_rotation pose/rotation");
  CHECK(refused(project::PlaceSource{.id = "first", .pose = pose}) == "unknown_source id");

  auto model = detector;
  model.key = "unknown";
  CHECK(refused(project::ChangeModel{.id = "source", .model = model}) == "unknown_model model/key");
  model.key = "sim-tracker";
  CHECK(refused(project::ChangeModel{.id = "source", .model = model}) == "unknown_stream type");

  CHECK(project::write(running.project()) == before);
  CHECK(notified.empty());
}

TEST_CASE_METHOD(Fixture, "refused link gives the reason and changes nothing") {
  const auto detector_id = add_source("sim-detector");
  const auto both_id = add_source("sim-both");
  const std::string before = project::write(running.project());

  CHECK(refused(project::LinkDevice{.id = detector_id, .device = link_to("unknown")}) ==
        "device_not_connected device/key");
  CHECK(refused(project::LinkDevice{.id = detector_id, .device = link_to("SIM-0003")}) ==
        "other_model device/key");
  auto device = link_to("SIM-0004");
  device.stream = "unknown";
  CHECK(refused(project::LinkDevice{.id = both_id, .device = device}) ==
        "unknown_stream device/stream");
  // this stream exists, but the source receives detections
  device.stream = "targets";
  CHECK(refused(project::LinkDevice{.id = both_id, .device = device}) ==
        "unknown_stream device/stream");
  CHECK(refused(project::LinkDevice{.id = detector_id, .device = link_to("SIM-0001")}) ==
        "stream_already_used device/stream");
  CHECK(refused(project::UnlinkDevice{.id = detector_id}) == "no_device id");

  CHECK(project::write(running.project()) == before);
}

TEST_CASE_METHOD(Fixture, "command saves the project and notifies its new revision") {
  accepted(project::RenameProject{.name = "Renamed"});

  CHECK(read_text(path) == project::write(running.project()));
  CHECK(notified == std::vector<std::uint64_t>{1});
}

TEST_CASE_METHOD(Fixture, "change stays active when it cannot be saved") {
  // a folder cannot be replaced by a file
  std::filesystem::create_directories(path / "folder");

  const auto answer = accepted(project::RenameProject{.name = "Renamed"});

  CHECK(answer.save_problem.value_or(graph::Refusal{}).code == "unwritable_file");
  CHECK(running.project().name == "Renamed");
}

TEST_CASE_METHOD(Fixture, "log has who changed a setting and its previous value") {
  logging::start(
      logging::Config{"test", "test-1", logging::ConsoleFormat::automatic, folder.file("logs")});

  accepted(project::ChangeSettings{.id = "first", .settings = {{"x", 1.0}}});

  std::ifstream log(folder.file("logs") / "test-1.jsonl");
  std::string line;
  REQUIRE(std::getline(log, line));
  const auto json = nlohmann::json::parse(line);
  CHECK(json.at("event") == "project_changed");
  CHECK(json.at("change") == "change_settings");
  CHECK(json.at("operator") == "first");
  CHECK(json.at("previous") == nlohmann::json{{"x", 0}});
  CHECK(json.at("value") == nlohmann::json{{"x", 1}});
  CHECK(json.at("revision") == 1);
  CHECK(json.at("session") == "test");
}

TEST_CASE_METHOD(Fixture, "commands from several threads are all applied") {
  constexpr std::size_t thread_count = 4;
  constexpr std::size_t commands_per_thread = 25;

  std::vector<std::thread> threads;
  for (std::size_t i = 0; i < thread_count; ++i) {
    threads.emplace_back([&] {
      for (std::size_t j = 0; j < commands_per_thread; ++j) {
        running.execute(
            {.revision = 0,
             .change =
                 project::AddOperator{
                     .space = "space", .type = "translate", .name = "Added", .canvas = canvas}},
            "test");
      }
    });
  }
  for (auto& thread : threads) {
    thread.join();
  }

  constexpr std::size_t total = thread_count * commands_per_thread;
  CHECK(running.project().revision == total);
  CHECK(space().operators.size() == 2 + total);
}
