// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "graph/live_scheduler.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "graph/graph.hpp"
#include "graph/inbox.hpp"
#include "graph/message.hpp"
#include "graph/operator.hpp"

namespace graph = stilltracking::graph;

namespace {

graph::Result message_at(std::int64_t time) {
  return {
      .output = "out",
      .message = std::make_shared<const graph::Message>(graph::Message{.time = time, .data = {}})};
}

// what an operator received, that the test can read and wait for from its own thread
class Journal {
 private:
  std::mutex mutex_;
  std::condition_variable changed_;
  std::vector<std::int64_t> times_;

 public:
  void write(std::int64_t time) {
    {
      const std::scoped_lock lock(mutex_);
      times_.push_back(time);
    }
    changed_.notify_all();
  }

  // waits until there are this many times. Gives up after 3 seconds, and the checks then fail
  std::vector<std::int64_t> wait_for(std::size_t count) {
    std::unique_lock lock(mutex_);
    changed_.wait_for(lock, std::chrono::seconds(3), [&] { return times_.size() >= count; });
    return times_;
  }
};

struct Journals {
  Journal data;
  Journal ticks;
  // an operator holds this mutex while it works, so a test can block it
  std::mutex gate;
};

// writes down what it receives, and passes the messages on
class Recorder : public graph::Operator {
 private:
  std::shared_ptr<Journals> journals_;

 public:
  explicit Recorder(std::shared_ptr<Journals> journals) : journals_(std::move(journals)) {}

  std::vector<graph::Result> on_data(std::string_view /*input*/,
                                     const graph::MessagePtr& message) override {
    journals_->data.write(message->time);
    const std::scoped_lock lock(journals_->gate);
    return {{.output = "out", .message = message}};
  }

  std::vector<graph::Result> on_tick(std::int64_t time) override {
    journals_->ticks.write(time);
    return {};
  }
};

// source -> first -> second
struct Chain {
  std::shared_ptr<Journals> first = std::make_shared<Journals>();
  std::shared_ptr<Journals> second = std::make_shared<Journals>();
  graph::LiveScheduler scheduler;

  Chain() {
    scheduler.edit([this](graph::Graph& graph) {
      graph.add("source",
                {.description = {.type = "source", .outputs = {port("out")}}, .instance = nullptr});
      graph.add("first", recorder(first, std::nullopt));
      graph.add("second", recorder(second, std::chrono::milliseconds(1)));
      graph.connect({.from = "source", .output = "out", .to = "first", .input = "in"});
      graph.connect({.from = "first", .output = "out", .to = "second", .input = "in"});
    });
  }

  static graph::Port port(const char* name) {
    return {.name = name, .type = graph::DataType::detections};
  }

  static graph::Node recorder(const std::shared_ptr<Journals>& journals,
                              std::optional<std::chrono::milliseconds> tick_period) {
    return {.description = {.type = "recorder",
                            .inputs = {port("in")},
                            .outputs = {port("out")},
                            .tick_period = tick_period},
            .instance = std::make_unique<Recorder>(journals)};
  }
};

}  // namespace

TEST_CASE_METHOD(Chain, "live scheduler passes messages from operator to operator, in order") {
  scheduler.send("source", message_at(1));
  scheduler.send("source", message_at(2));
  scheduler.send("source", message_at(3));
  CHECK(second->data.wait_for(3) == std::vector<std::int64_t>{1, 2, 3});
}

TEST_CASE_METHOD(Chain, "live scheduler keeps ticking when no more data comes") {
  scheduler.send("source", message_at(0));
  const auto ticks = second->ticks.wait_for(3);
  REQUIRE(ticks.size() >= 3);
  CHECK(ticks.front() >= 1'000'000);
  CHECK(std::ranges::is_sorted(ticks));
}

TEST_CASE_METHOD(Chain, "live scheduler drops and counts when an operator is too slow") {
  constexpr std::int64_t too_many = 10;
  constexpr auto sent = static_cast<std::int64_t>(graph::Inbox::limit) + too_many;
  {
    // the first operator is stuck on message 0, while the others arrive
    const std::scoped_lock lock(first->gate);
    scheduler.send("source", message_at(0));
    first->data.wait_for(1);
    for (std::int64_t time = 1; time <= sent; ++time) {
      scheduler.send("source", message_at(time));
    }
    CHECK(scheduler.dropped("first") == too_many);
  }

  // it then handles only the newest ones, so the delay cannot grow
  const auto times = first->data.wait_for(1 + graph::Inbox::limit);
  REQUIRE(times.size() == 1 + graph::Inbox::limit);
  CHECK(times.at(1) == too_many + 1);
  CHECK(times.back() == sent);
}

TEST_CASE_METHOD(Chain, "live scheduler edits the graph without waiting for a busy operator") {
  std::unique_lock busy(first->gate);
  scheduler.send("source", message_at(1));
  first->data.wait_for(1);

  scheduler.edit([](graph::Graph& graph) {
    graph.connect({.from = "source", .output = "out", .to = "second", .input = "in"});
  });
  scheduler.send("source", message_at(2));
  CHECK(second->data.wait_for(1) == std::vector<std::int64_t>{2});

  // removing the busy operator waits for it, but the others keep running
  std::thread remover(
      [this] { scheduler.edit([](graph::Graph& graph) { graph.remove("first"); }); });
  scheduler.send("source", message_at(3));
  CHECK(second->data.wait_for(2) == std::vector<std::int64_t>{2, 3});

  busy.unlock();
  remover.join();
}

TEST_CASE_METHOD(Chain, "live scheduler can be edited while messages arrive") {
  constexpr int edits = 50;
  std::thread sender([this] {
    for (std::int64_t time = 0; time < edits; ++time) {
      scheduler.send("source", message_at(time));
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
  });
  for (int edit = 0; edit < edits; ++edit) {
    scheduler.edit([this](graph::Graph& graph) {
      graph.remove("second");
      graph.add("second", recorder(second, std::nullopt));
      graph.connect({.from = "first", .output = "out", .to = "second", .input = "in"});
    });
  }
  sender.join();

  // the first operator was never removed, so it missed nothing
  CHECK(first->data.wait_for(edits).size() + scheduler.dropped("first") == edits);
}
