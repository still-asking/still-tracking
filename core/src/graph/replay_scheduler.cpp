// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "graph/replay_scheduler.hpp"

#include <algorithm>
#include <chrono>
#include <exception>
#include <format>
#include <stilltracking/log.hpp>
#include <utility>

namespace stilltracking::graph {

namespace {

constexpr logging::Logger logger = logging::Logger{"graph"};
constexpr logging::Event operator_failed = logging::Event{"operator_failed"};
constexpr logging::Event unknown_output = logging::Event{"unknown_output"};

// an operator that fails must not stop the others
template <typename Action>
void run_safely(const std::string& id, Action action) {
  try {
    action();
  } catch (const std::exception& error) {
    logger.error(operator_failed, std::format("operator '{}' failed", id),
                 {{"operator", id}, {"error", error.what()}});
  }
}

}  // namespace

void ReplayScheduler::send(const std::string& from, const Result& result) {
  const auto sender = graph_.nodes().find(from);
  if (sender == graph_.nodes().end()) {
    return;
  }

  const auto& outputs = sender->second.description.outputs;
  if (std::ranges::find(outputs, result.output, &Port::name) == outputs.end()) {
    logger.error(unknown_output,
                 std::format("operator '{}' has no output '{}'", from, result.output),
                 {{"operator", from}, {"output", result.output}});
    return;
  }

  for (const auto& connection : graph_.connections()) {
    if (connection.from == from && connection.output == result.output) {
      queue_.emplace(
          Moment{.time = result.message->time, .kind = Kind::data},
          Delivery{.to = connection.to, .input = connection.input, .message = result.message});
    }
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
