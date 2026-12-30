// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "graph/inbox.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <thread>
#include <variant>
#include <vector>

#include "graph/message.hpp"
#include "graph/setting.hpp"

namespace graph = stilltracking::graph;

namespace {

graph::InputMessage message_at(std::int64_t time) {
  return {
      .input = "in",
      .message = std::make_shared<const graph::Message>(graph::Message{.time = time, .data = {}})};
}

void push_messages(graph::Inbox& inbox, std::size_t count) {
  for (std::size_t time = 0; time < count; ++time) {
    inbox.push(message_at(static_cast<std::int64_t>(time)));
  }
}

// takes out everything that waits. Settings are written as -1
std::vector<std::int64_t> pop_all(graph::Inbox& inbox) {
  std::vector<std::int64_t> times;
  while (const auto item = inbox.pop(std::chrono::steady_clock::now())) {
    const auto* message = std::get_if<graph::InputMessage>(&*item);
    times.push_back(message != nullptr ? message->message->time : -1);
  }
  return times;
}

}  // namespace

TEST_CASE("inbox gives items in the order they arrived") {
  graph::Inbox inbox;
  inbox.push(message_at(1));
  inbox.push(graph::Settings{});
  inbox.push(message_at(2));
  CHECK(pop_all(inbox) == std::vector<std::int64_t>{1, -1, 2});
}

TEST_CASE("inbox drops and counts the oldest messages when it is full") {
  graph::Inbox inbox;
  push_messages(inbox, graph::Inbox::limit + 2);
  CHECK(inbox.dropped() == 2);

  const auto times = pop_all(inbox);
  CHECK(times.size() == graph::Inbox::limit);
  CHECK(times.front() == 2);
}

TEST_CASE("inbox never drops settings") {
  graph::Inbox inbox;
  inbox.push(graph::Settings{});
  push_messages(inbox, graph::Inbox::limit + 1);
  CHECK(inbox.dropped() == 1);

  const auto times = pop_all(inbox);
  CHECK(times.size() == graph::Inbox::limit + 1);
  CHECK(times.front() == -1);
}

TEST_CASE("inbox keeps its items while it is closed") {
  graph::Inbox inbox;
  inbox.push(message_at(1));
  inbox.close();
  CHECK(pop_all(inbox).empty());
  inbox.open();
  CHECK(pop_all(inbox) == std::vector<std::int64_t>{1});
}

TEST_CASE("inbox wakes a thread that waits") {
  graph::Inbox inbox;
  std::optional<graph::InboxItem> item;
  std::thread waiting([&] { item = inbox.pop(std::nullopt); });
  inbox.push(message_at(1));
  waiting.join();
  CHECK(item.has_value());
}
