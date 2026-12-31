// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "project/running_project.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <cstddef>
#include <future>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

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

namespace graph = stilltracking::graph;
namespace messages = stilltracking::messages;
namespace project = stilltracking::project;

namespace {

// a source connected to the operator "first", and an operator "second" that is not connected
project::Project test_project() {
  const project::Source source = {
      .id = "source", .name = "Source", .model = {.program = "driver-sim", .key = "sim-targets"}};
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

// a running project, and what the commands of a test need to read
struct Fixture {
  project::RunningProject running{test_project(), graphs_of(test_project())};

  project::Answer accepted(const project::Change& change) {
    const auto result = running.execute({.revision = 0, .change = change});
    if (const auto* refusal = std::get_if<graph::Refusal>(&result)) {
      FAIL(refusal->message);
    }
    return std::get<project::Answer>(result);
  }

  // the code of the refusal and the field at fault
  std::string refused(const project::Change& change) {
    const auto result = running.execute({.revision = 0, .change = change});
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

TEST_CASE_METHOD(Fixture, "rename operator changes its name") {
  CHECK(accepted(project::RenameOperator{.id = "first", .name = "Renamed"}).revision == 1);
  CHECK(space().operators.at(0).name == "Renamed");
}

TEST_CASE_METHOD(Fixture, "remove operator also removes its connections") {
  CHECK(accepted(project::RemoveOperator{.id = "first"}).revision == 1);

  REQUIRE(space().operators.size() == 1);
  CHECK(space().operators.front().id == "second");
  CHECK(space().connections.empty());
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

TEST_CASE_METHOD(Fixture, "move box changes the position of an operator or a source") {
  CHECK(accepted(project::MoveBox{.id = "first", .canvas = canvas}).revision == 1);
  CHECK(accepted(project::MoveBox{.id = "source", .canvas = canvas}).revision == 2);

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
  project::RunningProject running(test_project(), std::move(graphs));

  const auto result = running.execute(
      {.revision = 0, .change = project::ChangeSettings{.id = "first", .settings = {{"x", 1.0}}}});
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

  CHECK(refused(project::AddOperator{
            .space = "space", .type = "unknown", .name = "Third", .canvas = canvas}) ==
        "unknown_operator_type type");
  CHECK(refused(project::AddOperator{
            .space = "unknown", .type = "translate", .name = "Third", .canvas = canvas}) ==
        "unknown_space space");
  CHECK(refused(project::RenameOperator{.id = "unknown", .name = "Renamed"}) ==
        "unknown_operator id");
  CHECK(refused(project::RemoveOperator{.id = "unknown"}) == "unknown_operator id");
  CHECK(refused(project::MoveBox{.id = "unknown", .canvas = canvas}) == "unknown_operator id");
  // one value is right and the other is wrong
  CHECK(refused(project::ChangeSettings{.id = "first", .settings = {{"x", 1.0}, {"y", true}}}) ==
        "wrong_type y");
  CHECK(refused(project::Connect{{.from = "unknown", .to = "second"}}) == "unknown_operator from");
  // this one would close a loop
  CHECK(refused(project::Connect{{.from = "second", .to = "first"}}) == "loop ");
  CHECK(refused(project::Disconnect{{.from = "source", .to = "second"}}) == "unknown_connection ");

  CHECK(project::write(running.project()) == before);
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
             .change = project::AddOperator{
                 .space = "space", .type = "translate", .name = "Added", .canvas = canvas}});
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
