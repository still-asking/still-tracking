// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "graph/inbox.hpp"

#include <algorithm>
#include <utility>

namespace stilltracking::graph {

namespace {

bool is_message(const InboxItem& item) {
  return std::holds_alternative<InputMessage>(item);
}

}  // namespace

void Inbox::push(InboxItem item) {
  {
    const std::scoped_lock lock(mutex_);
    if (is_message(item)) {
      if (waiting_messages_ == limit) {
        items_.erase(std::ranges::find_if(items_, is_message));
        ++dropped_;
      } else {
        ++waiting_messages_;
      }
    }
    items_.push_back(std::move(item));
  }
  changed_.notify_one();
}

std::optional<InboxItem> Inbox::pop(std::optional<std::chrono::steady_clock::time_point> deadline) {
  std::unique_lock lock(mutex_);
  const auto ready = [this] { return !open_ || !items_.empty(); };
  if (deadline) {
    changed_.wait_until(lock, *deadline, ready);
  } else {
    changed_.wait(lock, ready);
  }

  if (!open_ || items_.empty()) {
    return std::nullopt;
  }
  InboxItem item = std::move(items_.front());
  items_.pop_front();
  if (is_message(item)) {
    --waiting_messages_;
  }
  return item;
}

void Inbox::close() {
  {
    const std::scoped_lock lock(mutex_);
    open_ = false;
  }
  changed_.notify_one();
}

bool Inbox::is_open() const {
  const std::scoped_lock lock(mutex_);
  return open_;
}

std::uint64_t Inbox::dropped() const {
  const std::scoped_lock lock(mutex_);
  return dropped_;
}

}  // namespace stilltracking::graph
