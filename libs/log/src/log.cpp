// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "stilltracking/log.hpp"

#include <spdlog/fmt/chrono.h>

#include <chrono>
#include <cstdio>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <string_view>

namespace stilltracking::logging {

// Helpers
namespace {

struct State {
  std::mutex mutex;
  Config config;
  std::chrono::steady_clock::time_point start_time = std::chrono::steady_clock::now();
  std::map<std::string, Level, std::less<>> log_levels;
};

State& state() {
  static State state;
  return state;
}

std::string_view level_name(Level level) {
  switch (level) {
    case Level::trace:
      return "trace";
    case Level::debug:
      return "debug";
    case Level::info:
      return "info";
    case Level::warn:
      return "warn";
    case Level::error:
      return "error";
    case Level::critical:
      return "critical";
  }
  return "unknown";
}

void write(Level level, std::string_view module_name, Event event, std::string_view msg,
           const Extras& extras) {
  State& current = state();

  // lock the mutex
  std::scoped_lock lock(current.mutex);

  // find what is the current log level of the module and return if the message log level is below
  Level current_module_level = Level::info;

  std::map<std::string, Level, std::less<>>::iterator it = current.log_levels.find(module_name);
  if (!(it == current.log_levels.end())) {
    // the module level is in the map
    current_module_level = it->second;
  }

  // if the message log level is lower than the current module level, we do nothing
  if (level < current_module_level) {
    return;
  }

  // create and populate the JSON line emplace
  Extras line = Extras::object();

  using namespace std::chrono;

  const auto now = system_clock::now();
  const auto elapsed = steady_clock::now() - current.start_time;

  line.emplace("t", fmt::format("{:%FT%T}Z", floor<microseconds>(now)));
  line.emplace("mono", duration<double>(floor<microseconds>(elapsed)).count());
  line.emplace("level", level_name(level));
  line.emplace("program", current.config.program);
  line.emplace("instance", current.config.instance);
  line.emplace("module", module_name);
  if (!event.name.empty()) {
    line.emplace("event", event.name);
  }
  line.emplace("msg", msg);

  // add the extras
  line.insert(extras.begin(), extras.end());

  // print
  std::puts(line.dump(-1, ' ', false, Extras::error_handler_t::replace).c_str());
}

}  // namespace

void Logger::trace(std::string_view msg, const Extras& extras) const {
  write(Level::trace, Logger::module_, Event{""}, msg, extras);
}

void Logger::debug(std::string_view msg, const Extras& extras) const {
  write(Level::debug, Logger::module_, Event{""}, msg, extras);
}

void Logger::info(Event event, std::string_view msg, const Extras& extras) const {
  write(Level::info, Logger::module_, event, msg, extras);
}

void Logger::warn(Event event, std::string_view msg, const Extras& extras) const {
  write(Level::warn, Logger::module_, event, msg, extras);
}

void Logger::error(Event event, std::string_view msg, const Extras& extras) const {
  write(Level::error, Logger::module_, event, msg, extras);
}

void Logger::critical(Event event, std::string_view msg, const Extras& extras) const {
  write(Level::critical, Logger::module_, event, msg, extras);
}

void set_level(std::string_view module_name, Level new_level) {
  State& current = state();
  std::scoped_lock lock(current.mutex);
  current.log_levels.insert_or_assign(std::string(module_name), new_level);
}

void start(const Config& config) {
  State& current = state();
  std::scoped_lock lock(current.mutex);
  current.config = config;
}

}  // namespace stilltracking::logging
