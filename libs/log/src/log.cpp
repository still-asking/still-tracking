// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "stilltracking/log.hpp"

#include <spdlog/common.h>
#include <spdlog/fmt/chrono.h>
#include <spdlog/logger.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <unistd.h>

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>

namespace stilltracking::logging {

// Helpers
namespace {

std::shared_ptr<spdlog::logger> make_console() {
  auto sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
  auto console = std::make_shared<spdlog::logger>("console", sink);
  console->set_level(spdlog::level::trace);  // write() already filters levels
  console->set_pattern("%^%v%$");            // the text only, coloured by level
  return console;
}

constexpr std::size_t max_file_size = std::size_t{10} * 1024 * 1024;  // 10 MB
constexpr std::size_t max_old_files = 5;

std::shared_ptr<spdlog::logger> make_file(const Config& config) {
  std::filesystem::path path = config.log_folder / (config.instance + ".jsonl");

  auto sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(path.string(), max_file_size,
                                                                     max_old_files);
  auto file = std::make_shared<spdlog::logger>("file", sink);
  file->set_level(spdlog::level::trace);  // write() already filters levels
  file->set_pattern("%v");                // the text only no colors
  file->flush_on(spdlog::level::trace);
  return file;
}

struct State {
  std::mutex mutex;
  Config config;
  std::chrono::steady_clock::time_point start_time = std::chrono::steady_clock::now();
  std::map<std::string, Level, std::less<>> log_levels;
  std::shared_ptr<spdlog::logger> console = make_console();
  std::shared_ptr<spdlog::logger> file;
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

bool wants_json(ConsoleFormat console_format) {
  if (console_format == ConsoleFormat::automatic) {
    return isatty(STDOUT_FILENO) == 0;
  } else if (console_format == ConsoleFormat::json) {
    return true;
  } else {
    return false;
  }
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

  const auto spdlog_level = static_cast<spdlog::level::level_enum>(level);
  std::string json = line.dump(-1, ' ', false, Extras::error_handler_t::replace);

  if (wants_json(current.config.console_format)) {
    current.console->log(spdlog_level, json);
  } else {
    std::string text = fmt::format("{:%T} {:<8} {}: {}", floor<milliseconds>(now),
                                   level_name(level), module_name, msg);
    if (!extras.empty()) {
      text += " " + extras.dump(-1, ' ', false, Extras::error_handler_t::replace);
    }
    current.console->log(spdlog_level, text);
  }

  if (current.file) {
    current.file->log(spdlog_level, json);
  }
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
  current.file = make_file(config);
}

}  // namespace stilltracking::logging
