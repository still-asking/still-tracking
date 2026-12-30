// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "graph/replay_scheduler.hpp"

#include <chrono>

#include "graph/scheduling.hpp"

namespace stilltracking::graph {

void ReplayScheduler::send(const std::string& from, const Result& result) {
  for (const auto& connection : connections_from(graph_, from, result)) {
    queue_.emplace(
        Moment{.time = result.message->time, .kind = Kind::data},
        Delivery{.to = connection.to, .input = connection.input, .message = result.message});
  }
}

void ReplayScheduler::send_all(const std::string& from, const std::vector<Result>& results) {
  for (const auto& result : results) {
    send(from, result);
  }
}

void ReplayScheduler::change_settings(const std::string& id, const Settings& settings) {
  const auto node = graph_.nodes().find(id);
  if (node != graph_.nodes().end()) {
    run_safely(id, [&] { node->second.instance->on_settings(settings); });
  }
}

void ReplayScheduler::run_until(std::int64_t end) {
  while (!queue_.empty() && queue_.begin()->first.time <= end) {
    const auto next = queue_.extract(queue_.begin());
    deliver(next.key(), next.mapped());
  }
}

void ReplayScheduler::deliver(const Moment& moment, const Delivery& delivery) {
  const auto found = graph_.nodes().find(delivery.to);
  if (found == graph_.nodes().end()) {
    // the operator was removed after this message was sent
    ticking_.erase(delivery.to);
    return;
  }
  const std::string& id = found->first;
  const Node& node = found->second;

  // the first message starts the ticks, then each tick prepares the next one
  if (moment.kind == Kind::tick || !ticking_.contains(id)) {
    schedule_tick(id, node, moment.time);
  }

  run_safely(id, [&] {
    if (moment.kind == Kind::tick) {
      send_all(id, node.instance->on_tick(moment.time));
    } else {
      send_all(id, node.instance->on_data(delivery.input, delivery.message));
    }
  });
}

void ReplayScheduler::schedule_tick(const std::string& id, const Node& node, std::int64_t now) {
  if (!node.description.tick_period) {
    return;
  }
  const std::chrono::nanoseconds period = *node.description.tick_period;
  queue_.emplace(Moment{.time = now + period.count(), .kind = Kind::tick}, Delivery{.to = id});
  ticking_.insert(id);
}

}  // namespace stilltracking::graph
