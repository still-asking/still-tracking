// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <shared_mutex>
#include <string>
#include <thread>
#include <vector>

#include "graph/graph.hpp"
#include "graph/inbox.hpp"
#include "graph/operator.hpp"
#include "graph/setting.hpp"

namespace stilltracking::graph {

// runs a graph with one thread per operator. every public function can be called from any thread
class LiveScheduler {
 private:
  using Clock = std::chrono::steady_clock;

  // one operator with its inbox and its thread
  struct Worker {
    std::string id;
    std::shared_ptr<Operator> instance;
    std::optional<std::chrono::milliseconds> tick_period;
    Inbox inbox;
    std::thread thread;
    // only for the thread of the operator
    std::int64_t newest_time = std::numeric_limits<std::int64_t>::min();
    Clock::time_point newest_seen_at;
    std::optional<Clock::time_point> next_tick;
  };

  // protects the graph and the list of workers: shared to read them, exclusive to change them.
  // never held while an operator computes
  mutable std::shared_mutex graph_mutex_;
  Graph graph_;
  std::map<std::string, std::unique_ptr<Worker>> workers_;

  std::vector<std::unique_ptr<Worker>> take_removed_workers();
  void start_new_workers();

  void run(Worker& worker);
  void handle(Worker& worker, const InboxItem& item);
  void tick(Worker& worker);
  static void schedule_tick(Worker& worker);
  void send_all(const std::string& from, const std::vector<Result>& results);

 public:
  LiveScheduler() = default;
  LiveScheduler(const LiveScheduler&) = delete;
  LiveScheduler& operator=(const LiveScheduler&) = delete;
  LiveScheduler(LiveScheduler&&) = delete;
  LiveScheduler& operator=(LiveScheduler&&) = delete;
  ~LiveScheduler();

  // puts a message in the inbox of every operator connected to this output
  void send(const std::string& from, const Result& result);
  void change_settings(const std::string& id, const Settings& settings);
  // changes the graph while it runs. returns once the removed operators have finished their
  // current message, the others are not disturbed
  void edit(const std::function<void(Graph&)>& change);
  // the messages this operator lost because it was too slow
  std::uint64_t dropped(const std::string& id) const;
};

}  // namespace stilltracking::graph
