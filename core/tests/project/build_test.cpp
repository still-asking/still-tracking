// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "project/build.hpp"

#include <catch2/catch_test_macros.hpp>
#include <memory>
#include <string>
#include <variant>

#include "graph/graph.hpp"
#include "graph/message.hpp"
#include "graph/operator.hpp"
#include "graph/refusal.hpp"
#include "project/project.hpp"
#include "stilltracking/messages.hpp"

namespace graph = stilltracking::graph;
namespace messages = stilltracking::messages;
namespace project = stilltracking::project;

namespace {

// a source connected to a translate operator, in the first of two spaces
project::Project test_project() {
  const project::Source source = {
      .id = "source", .name = "Source", .model = {.program = "driver-sim", .key = "sim-targets"}};
  const project::Operator translate = {
      .id = "translate", .name = "Translate", .type = "translate", .settings = {{"x", 1.0}}};
  const project::Operator other = {.id = "other", .name = "Other", .type = "translate"};

  return project::Project{.id = "project",
                          .name = "Test project",
                          .spaces = {{.id = "space-1",
                                      .name = "Space 1",
                                      .sources = {source},
                                      .operators = {translate},
                                      .connections = {{.from = "source", .to = "translate"}}},
                                     {.id = "space-2", .name = "Space 2", .operators = {other}}}};
}

project::Graphs build_valid(const project::Project& to_build) {
  auto result = project::build_graphs(to_build);
  if (const auto* refusal = std::get_if<graph::Refusal>(&result)) {
    FAIL(refusal->message);
  }
  return std::get<project::Graphs>(result);
}

// the code of the refusal and its place, or "accepted"
std::string outcome(const project::Project& to_build) {
  const auto result = project::build_graphs(to_build);
  const auto* refusal = std::get_if<graph::Refusal>(&result);
  return refusal == nullptr ? "accepted" : refusal->code + " " + refusal->field;
}

}  // namespace

TEST_CASE("build makes one graph per space and fills in the names of a connection") {
  const auto graphs = build_valid(test_project());

  REQUIRE(graphs.size() == 2);
  const auto& first = graphs.at("space-1");
  CHECK(first.nodes().size() == 2);
  REQUIRE(first.connections().size() == 1);
  CHECK(first.connections().front() ==
        graph::Connection{
            .from = "source", .output = "detections", .to = "translate", .input = "detections"});
  CHECK(graphs.at("space-2").nodes().size() == 1);
}

TEST_CASE("build gives an operator its settings and the defaults of the others") {
  const auto graphs = build_valid(test_project());
  const auto& translate = graphs.at("space-1").nodes().at("translate");

  const messages::DetectionData detection{.position = messages::Vec3{1, 1, 1},
                                          .covariance = messages::Covariance{0, 0, 0, 0, 0, 0}};
  const auto results = translate.instance->on_data(
      "detections",
      std::make_shared<const graph::Message>(graph::Message{
          .data = messages::DetectionsData{
              .source = "source", .coordinate_system = "space-1", .detections = {detection}}}));

  REQUIRE(results.size() == 1);
  const auto& moved = std::get<messages::DetectionsData>(results.front().message->data);
  REQUIRE(moved.detections.size() == 1);
  CHECK(moved.detections.front().position.x() == 2);
  CHECK(moved.detections.front().position.y() == 1);
  CHECK(moved.detections.front().position.z() == 1);
}

TEST_CASE("build refuses an unknown type of operator") {
  auto changed = test_project();
  changed.spaces.at(0).operators.at(0).type = "unknown";

  CHECK(outcome(changed) == "unknown_operator_type /spaces/0/operators/0/type");
}

TEST_CASE("build refuses a setting that does not fit") {
  auto changed = test_project();
  changed.spaces.at(0).operators.at(0).settings = {{"x", true}};

  CHECK(outcome(changed) == "wrong_type /spaces/0/operators/0/settings/x");
}

TEST_CASE("build refuses an identifier used twice, even in two spaces") {
  auto changed = test_project();
  changed.spaces.at(1).operators.at(0).id = "translate";

  CHECK(outcome(changed) == "already_exists /spaces/1/operators/0/id");
}

TEST_CASE("build refuses a connection to an operator of another space") {
  auto changed = test_project();
  changed.spaces.at(0).connections.at(0).to = "other";

  CHECK(outcome(changed) == "unknown_operator /spaces/0/connections/0/to");
}

TEST_CASE("connect asks for the name when there are several inputs") {
  const graph::Port left{.name = "left", .type = graph::DataType::detections};
  const graph::Port right{.name = "right", .type = graph::DataType::detections};
  graph::Graph graph;
  graph.add("source",
            graph::Node{.description = {.type = "source", .outputs = {left}}, .instance = nullptr});
  graph.add("merge", graph::Node{.description = {.type = "merge", .inputs = {left, right}},
                                 .instance = nullptr});

  const auto refusal = project::connect(graph, {.from = "source", .to = "merge"});

  CHECK(refusal.value_or(graph::Refusal{}).code == "missing_port_name");
  CHECK(refusal.value_or(graph::Refusal{}).field == "input");
  CHECK_FALSE(project::connect(graph, {.from = "source", .to = "merge", .input = "right"}));
}
