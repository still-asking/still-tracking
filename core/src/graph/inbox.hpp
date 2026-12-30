// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <variant>

#include "graph/message.hpp"
#include "graph/setting.hpp"

namespace stilltracking::graph {

struct InputMessage {
  std::string input;
  MessagePtr message;
};

using InboxItem = std::variant<InputMessage, Settings>;

// What waits for one operator. Any thread can push, and only the thread of the operator pops.
// When too many messages wait, the oldest one is dropped and counted. Settings are never dropped.
class Inbox {
 private:
  mutable std::mutex mutex_;
  std::condition_variable changed_;
  std::deque<InboxItem> items_;
  std::size_t waiting_messages_ = 0;
  std::uint64_t dropped_ = 0;
  bool open_ = true;

 public:
  static constexpr std::size_t limit = 16;

  void push(InboxItem item);
  // waits for an item. returns nothing once the deadline has passed or the inbox is closed
  std::optional<InboxItem> pop(std::optional<std::chrono::steady_clock::time_point> deadline);
  // a closed inbox still accepts items, and keeps them until it opens again
  void close();
  void open();
  std::uint64_t dropped() const;
};

}  // namespace stilltracking::graph
