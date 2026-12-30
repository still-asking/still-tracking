// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "graph/graph.hpp"

#include <catch2/catch_test_macros.hpp>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "graph/message.hpp"
#include "graph/operator.hpp"

namespace graph = stilltracking::graph;

namespace {

// the graph only reads descriptions, so this operator does nothing
class Idle : public graph::Operator {
 public:
  std::vector<graph::Result> on_data(std::string_view /*input*/,
                                     const graph::MessagePtr& /*message*/) override {
    return {};
  }
};

// an operator with one input "in" of this type, and one output "out" with detections
graph::Node node_with_input(graph::DataType input_type) {
  return graph::Node{
      .description = {.type = "idle",
                      .inputs = {graph::Port{.name = "in", .type = input_type}},
                      .outputs = {graph::Port{.name = "out", .type = graph::DataType::detections}}},
      .instance = std::make_unique<Idle>()};
}

// three operators a, b and c, that accept each other's messages, and connections to try on them
struct ThreeOperators {
  graph::Graph graph;
  graph::Connection a_to_b{.from = "a", .output = "out", .to = "b", .input = "in"};
  graph::Connection b_to_c{.from = "b", .output = "out", .to = "c", .input = "in"};
  graph::Connection a_to_c{.from = "a", .output = "out", .to = "c", .input = "in"};
  graph::Connection c_to_a{.from = "c", .output = "out", .to = "a", .input = "in"};
  graph::Connection a_to_a{.from = "a", .output = "out", .to = "a", .input = "in"};

  ThreeOperators() {
    for (const auto* id : {"a", "b", "c"}) {
      graph.add(id, node_with_input(graph::DataType::detections));
    }
  }
};

// the code of a refusal, or "accepted"
std::string outcome(const std::optional<graph::Refusal>& refusal) {
  return refusal ? refusal->code : "accepted";
}

}  // namespace

TEST_CASE_METHOD(ThreeOperators, "graph accepts a connection between two ports of the same type") {
  CHECK(outcome(graph.connect(a_to_b)) == "accepted");
  CHECK(graph.connections() == std::vector{a_to_b});
}

TEST_CASE_METHOD(ThreeOperators, "graph refuses a connection between two different types") {
  graph.add("d", node_with_input(graph::DataType::targets));
  CHECK(outcome(graph.connect({.from = "a", .output = "out", .to = "d", .input = "in"})) ==
        "type_mismatch");
  CHECK(graph.connections().empty());
}

TEST_CASE_METHOD(ThreeOperators, "graph refuses a loop") {
  graph.connect(a_to_b);
  graph.connect(b_to_c);
  CHECK(outcome(graph.connect(c_to_a)) == "loop");
  CHECK(outcome(graph.connect(a_to_a)) == "loop");
}

TEST_CASE_METHOD(ThreeOperators, "graph accepts two paths between the same operators") {
  graph.connect(a_to_b);
  graph.connect(b_to_c);
  CHECK(outcome(graph.connect(a_to_c)) == "accepted");
}

TEST_CASE_METHOD(ThreeOperators, "graph removes the connections of a removed operator") {
  graph.connect(a_to_b);
  graph.connect(b_to_c);
  graph.connect(a_to_c);
  CHECK(outcome(graph.remove("b")) == "accepted");
  CHECK(graph.connections() == std::vector{a_to_c});
}
