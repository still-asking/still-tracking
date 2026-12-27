// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>

namespace stilltracking::logging {

enum class Level { trace, debug, info, warn, error, critical };

enum class ConsoleFormat { automatic, readable, json };

using Extras = nlohmann::ordered_json;

struct Event {
  constexpr explicit Event(std::string_view event_name) : name(event_name) {}

  std::string_view name;
};

struct Config {
  std::string program;
  std::string instance;
  ConsoleFormat console_format = ConsoleFormat::automatic;
  std::filesystem::path log_folder = "logs";
};

class Logger {
 private:
  std::string_view module_;

 public:
  constexpr explicit Logger(std::string_view module_name) : module_(module_name) {}

  void trace(std::string_view msg, const Extras& extras = Extras::object()) const;
  void debug(std::string_view msg, const Extras& extras = Extras::object()) const;
  void info(Event event, std::string_view msg, const Extras& extras = Extras::object()) const;
  void warn(Event event, std::string_view msg, const Extras& extras = Extras::object()) const;
  void error(Event event, std::string_view msg, const Extras& extras = Extras::object()) const;
  void critical(Event event, std::string_view msg, const Extras& extras = Extras::object()) const;
};

void set_level(std::string_view module_name, Level new_level);
void start(const Config& config);

}  // namespace stilltracking::logging
