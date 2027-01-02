// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <span>
#include <stilltracking/log.hpp>
#include <stilltracking/refusal.hpp>
#include <string>
#include <thread>
#include <variant>

#include "config.hpp"
#include "connection.hpp"

namespace logging = stilltracking::logging;
namespace sim = stilltracking::drivers::sim;

namespace {
constexpr logging::Event started = logging::Event{"started"};
constexpr logging::Event not_started = logging::Event{"not_started"};
constexpr logging::Event not_connected = logging::Event{"not_connected"};
constexpr logging::Event stopped = logging::Event{"stopped"};
constexpr logging::Logger logger = logging::Logger{"main"};

constexpr std::chrono::seconds pause_between_attempts{1};

// set by Ctrl+C, and by the stop of a container. the program looks at it at least once a second
std::atomic<bool>& stop_requested() {
  static std::atomic<bool> requested = false;
  return requested;
}

void request_stop(int /*signal*/) {
  stop_requested() = true;
}
}  // namespace

// the only argument is the configuration file
int main(int argc, char** argv) {
  try {
    std::signal(SIGINT, request_stop);
    std::signal(SIGTERM, request_stop);
    logging::start(logging::Config{"driver-sim", "driver-sim-1"});
    logger.info(started, "simulated driver started");

    const std::span arguments(argv, static_cast<std::size_t>(argc));
    const std::filesystem::path path = arguments.size() > 1 ? arguments[1] : "driver-sim.json";
    const auto opened = sim::open_config(path);
    if (const auto* refusal = std::get_if<stilltracking::Refusal>(&opened)) {
      logger.error(not_started, refusal->message,
                   {{"path", path.string()}, {"code", refusal->code}, {"field", refusal->field}});
      return EXIT_FAILURE;
    }

    std::string last_problem;  // the same problem is logged once in a row
    while (!stop_requested()) {
      const auto problem = sim::run_connection(std::get<sim::Config>(opened), stop_requested());
      if (problem && problem->code != last_problem) {
        logger.warn(not_connected, problem->message + ". trying again every second",
                    {{"code", problem->code}});
      }
      last_problem = problem ? problem->code : "";
      if (!stop_requested()) {
        std::this_thread::sleep_for(pause_between_attempts);
      }
    }
    logger.info(stopped, "simulated driver stopped");
  } catch (const std::exception& error) {
    std::cerr << error.what();
    return EXIT_FAILURE;
  }
}
