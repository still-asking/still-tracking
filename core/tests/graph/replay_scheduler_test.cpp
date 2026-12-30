// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "graph/replay_scheduler.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <stilltracking/messages.hpp>
#include <string_view>
#include <vector>

#include "graph/graph.hpp"
#include "graph/message.hpp"
#include "graph/operator.hpp"
#include "operators/translate.hpp"

namespace graph = stilltracking::graph;
namespace messages = stilltracking::messages;
namespace operators = stilltracking::operators;

namespace {

constexpr std::int64_t ms = 1'000'000;

// one detection at this x
graph::Result detection(std::int64_t time, float x) {
  return {.output = "detections",
          .message = std::make_shared<const graph::Message>(graph::Message{
              .time = time,
              .data = messages::DetectionsData{
                  .source = "source",
                  .coordinate_system = "space",
                  .detections = {{.position = messages::Vec3(x, 0, 0), .covariance = {}}}}})};
}

struct Received {
  std::vector<std::int64_t> times;
  std::vector<float> positions;
  std::vector<std::int64_t> ticks;
};

// writes down what it receives, and fails on purpose on a detection at a negative x
class Recorder : public graph::Operator {
 private:
  Received* received_;

 public:
  explicit Recorder(Received* received) : received_(received) {}

  std::vector<graph::Result> on_data(std::string_view /*input*/,
                                     const graph::MessagePtr& message) override {
    const auto& data = std::get<messages::DetectionsData>(message->data);
    const float x = data.detections.front().position.x();
    if (x < 0) {
      throw std::runtime_error("negative x");
    }
    received_->times.push_back(message->time);
    received_->positions.push_back(x);
    return {};
  }

  std::vector<graph::Result> on_tick(std::int64_t time) override {
    received_->ticks.push_back(time);
    return {};
  }
};

// source -> translate -> recorder, where translate adds 1 to x and recorder ticks every ms
struct Chain {
  Received received;
  graph::ReplayScheduler scheduler;

  Chain() {
    const graph::Port port{.name = "detections", .type = graph::DataType::detections};
    scheduler.graph().add(
        "source", {.description = {.type = "source", .outputs = {port}}, .instance = nullptr});
    scheduler.graph().add("translate", {.description = operators::Translate::description(),
                                        .instance = std::make_unique<operators::Translate>()});
    scheduler.graph().add("recorder", {.description = {.type = "recorder",
                                                       .inputs = {port},
                                                       .tick_period = std::chrono::milliseconds(1)},
                                       .instance = std::make_unique<Recorder>(&received)});
    connect("source", "translate");
    connect("translate", "recorder");
    scheduler.change_settings("translate", {{"x", 1.0}, {"y", 0.0}, {"z", 0.0}});
  }

  void connect(const char* from, const char* to) {
    scheduler.graph().connect(
        {.from = from, .output = "detections", .to = to, .input = "detections"});
  }
};

}  // namespace

TEST_CASE_METHOD(Chain, "replay scheduler passes a message from operator to operator") {
  scheduler.send("source", detection(0, 1));
  scheduler.run_until(0);
  CHECK(received.positions == std::vector<float>{2});
}

TEST_CASE_METHOD(Chain, "replay scheduler delivers messages in the order of their time") {
  scheduler.send("source", detection(3, 1));
  scheduler.send("source", detection(1, 1));
  scheduler.send("source", detection(2, 1));
  scheduler.run_until(3);
  CHECK(received.times == std::vector<std::int64_t>{1, 2, 3});
}

TEST_CASE_METHOD(Chain, "replay scheduler sends one output to every connected input") {
  connect("source", "recorder");
  scheduler.send("source", detection(0, 1));
  scheduler.run_until(0);
  CHECK(received.positions == std::vector<float>{1, 2});
}

TEST_CASE_METHOD(Chain, "replay scheduler keeps ticking when no more data comes") {
  scheduler.send("source", detection(0, 1));
  scheduler.run_until(3 * ms);
  CHECK(received.ticks == std::vector<std::int64_t>{1 * ms, 2 * ms, 3 * ms});
}

TEST_CASE_METHOD(Chain, "replay scheduler continues after an operator fails") {
  scheduler.send("source", detection(1, -3));
  scheduler.send("source", detection(2, 1));
  scheduler.run_until(2);
  CHECK(received.times == std::vector<std::int64_t>{2});
}
