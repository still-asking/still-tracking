// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "graph/live_scheduler.hpp"

#include <mutex>
#include <utility>
#include <variant>

#include "graph/scheduling.hpp"

namespace stilltracking::graph {

LiveScheduler::~LiveScheduler() {
  edit([](Graph& graph) { graph = Graph{}; });
}

void LiveScheduler::send(const std::string& from, const Result& result) {
  const std::shared_lock lock(graph_mutex_);
  for (const auto& connection : connections_from(graph_, from, result)) {
    workers_.at(connection.to)
        ->inbox.push(InputMessage{.input = connection.input, .message = result.message});
  }
}

void LiveScheduler::send_all(const std::string& from, const std::vector<Result>& results) {
  for (const auto& result : results) {
    send(from, result);
  }
}

void LiveScheduler::change_settings(const std::string& id, const Settings& settings) {
  const std::shared_lock lock(graph_mutex_);
  const auto worker = workers_.find(id);
  if (worker != workers_.end()) {
    worker->second->inbox.push(settings);
  }
}

std::uint64_t LiveScheduler::dropped(const std::string& id) const {
  const std::shared_lock lock(graph_mutex_);
  const auto worker = workers_.find(id);
  return worker == workers_.end() ? 0 : worker->second->inbox.dropped();
}

void LiveScheduler::edit(const std::function<void(Graph&)>& change) {
  std::vector<std::unique_ptr<Worker>> removed;
  {
    const std::unique_lock lock(graph_mutex_);
    change(graph_);
    removed = take_removed_workers();
    start_new_workers();
  }

  // the lock is released, so the others keep running while these ones finish
  for (const auto& worker : removed) {
    worker->inbox.close();
  }
  for (const auto& worker : removed) {
    worker->thread.join();
  }
}

std::vector<std::unique_ptr<LiveScheduler::Worker>> LiveScheduler::take_removed_workers() {
  std::vector<std::unique_ptr<Worker>> removed;
  for (auto& [id, worker] : workers_) {
    const auto node = graph_.nodes().find(id);
    // an operator can also be replaced by another one with the same identifier
    if (node == graph_.nodes().end() || node->second.instance != worker->instance) {
      removed.push_back(std::move(worker));
    }
  }
  std::erase_if(workers_, [](const auto& entry) { return entry.second == nullptr; });
  return removed;
}

void LiveScheduler::start_new_workers() {
  for (const auto& [id, node] : graph_.nodes()) {
    // a source has no operator to run
    if (node.instance == nullptr || workers_.contains(id)) {
      continue;
    }
    auto worker = std::make_unique<Worker>();
    worker->id = id;
    worker->instance = node.instance;
    worker->tick_period = node.description.tick_period;
    worker->thread = std::thread(&LiveScheduler::run, this, std::ref(*worker));
    workers_.emplace(id, std::move(worker));
  }
}

void LiveScheduler::run(Worker& worker) {
  while (worker.inbox.is_open()) {
    // ticks come first, or an overloaded operator would never get one
    if (worker.next_tick && Clock::now() >= *worker.next_tick) {
      tick(worker);
    } else if (const auto item = worker.inbox.pop(worker.next_tick)) {
      handle(worker, *item);
    }
  }
}

void LiveScheduler::handle(Worker& worker, const InboxItem& item) {
  if (const auto* settings = std::get_if<Settings>(&item)) {
    run_safely(worker.id, [&] { worker.instance->on_settings(*settings); });
    return;
  }

  const auto& received = std::get<InputMessage>(item);
  if (received.message->time >= worker.newest_time) {
    worker.newest_time = received.message->time;
    worker.newest_seen_at = Clock::now();
  }
  // the first message starts the ticks
  if (!worker.next_tick) {
    schedule_tick(worker);
  }
  run_safely(worker.id, [&] {
    send_all(worker.id, worker.instance->on_data(received.input, received.message));
  });
}

void LiveScheduler::tick(Worker& worker) {
  // the time of the data, moved forward by the real time elapsed since
  const std::chrono::nanoseconds elapsed = Clock::now() - worker.newest_seen_at;
  const std::int64_t time = worker.newest_time + elapsed.count();
  run_safely(worker.id, [&] { send_all(worker.id, worker.instance->on_tick(time)); });

  // counted from the end of this tick, so that a slow one leaves time for the messages
  schedule_tick(worker);
}

void LiveScheduler::schedule_tick(Worker& worker) {
  if (worker.tick_period) {
    worker.next_tick = Clock::now() + *worker.tick_period;
  }
}

}  // namespace stilltracking::graph
