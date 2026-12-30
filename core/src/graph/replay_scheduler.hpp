// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "graph/graph.hpp"
#include "graph/message.hpp"
#include "graph/operator.hpp"
#include "graph/setting.hpp"

namespace stilltracking::graph {

// runs a whole graph on the calling thread, in the order of the message times
class ReplayScheduler {
 private:
  enum class Kind { data, tick };

  // at the same time, data comes before ticks
  struct Moment {
    std::int64_t time;
    Kind kind;

    auto operator<=>(const Moment&) const = default;
  };

  struct Delivery {
    std::string to;
    std::string input = {};
    MessagePtr message = nullptr;
  };

  Graph graph_;
  std::multimap<Moment, Delivery> queue_;
  std::set<std::string> ticking_;

  void send_all(const std::string& from, const std::vector<Result>& results);
  void schedule_tick(const std::string& id, const Node& node, std::int64_t now);
  void deliver(const Moment& moment, const Delivery& delivery);

 public:
  Graph& graph() {
    return graph_;
  }

  // queues a message for every input connected to this output
  void send(const std::string& from, const Result& result);
  // takes effect at once, before the messages still in the queue
  void change_settings(const std::string& id, const Settings& settings);
  // delivers every message and tick up to this time, included
  void run_until(std::int64_t end);
};

}  // namespace stilltracking::graph
