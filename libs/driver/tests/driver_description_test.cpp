// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stilltracking/driver_description.hpp>
#include <stilltracking/log.hpp>
#include <stilltracking/refusal.hpp>
#include <string>
#include <variant>
#include <vector>

namespace driver = stilltracking::driver;
namespace logging = stilltracking::logging;

namespace {

// a valid description, that each test changes
nlohmann::json test_description() {
  return nlohmann::json::parse(R"({
    "format": 1,
    "program": "driver-test",
    "name": "Test driver",
    "models": [
      {
        "key": "test-model",
        "name": "Test model",
        "streams": [{ "key": "detections", "type": "detections", "level": "detections" }],
        "settings": [
          { "name": "rate", "type": "number", "min": 1, "max": 50, "default": 25 },
          { "name": "mode", "type": "choice", "choices": ["fast", "precise"], "default": "fast" }
        ]
      }
    ]
  })");
}

// the refusal of this description, or one with the code "accepted"
stilltracking::Refusal outcome(const nlohmann::json& description) {
  const auto result = driver::read_description(description.dump());
  const auto* refusal = std::get_if<stilltracking::Refusal>(&result);
  return refusal == nullptr ? stilltracking::Refusal{.code = "accepted", .message = "", .field = ""}
                            : *refusal;
}

bool mentions(const stilltracking::Refusal& refusal, const std::string& text) {
  return refusal.message.find(text) != std::string::npos;
}

void write_file(const std::filesystem::path& folder, const std::string& text) {
  std::filesystem::create_directories(folder);
  std::ofstream(folder / "driver.json") << text;
}

}  // namespace

TEST_CASE("description of the simulated driver is read") {
  const auto drivers = driver::load_descriptions(DRIVERS_FOLDER);

  const auto& simulator = drivers.at("driver-sim");
  REQUIRE(simulator.models.size() == 1);
  const auto& model = simulator.models.front();
  CHECK(model.key == "sim-detector");
  REQUIRE(model.streams.size() == 1);
  CHECK(model.streams.front().key == "detections");
  CHECK(model.streams.front().type == "detections");
  CHECK(model.streams.front().level == "detections");

  std::vector<std::string> settings;
  for (const auto& setting : model.settings) {
    settings.push_back(setting.name);
  }
  CHECK(settings == std::vector<std::string>{"path", "size", "speed", "rate", "noise"});
}

TEST_CASE("description with a missing or wrong field is refused") {
  auto missing = test_description();
  missing["models"][0].erase("name");
  CHECK(outcome(missing).code == "missing_field");
  CHECK(outcome(missing).field == "/models/0/name");

  auto wrong = test_description();
  wrong["models"][0]["settings"][0]["min"] = "one";
  CHECK(outcome(wrong).code == "wrong_type");
  CHECK(outcome(wrong).field == "/models/0/settings/0/min");
}

TEST_CASE("unknown type of setting is refused") {
  auto description = test_description();
  description["models"][0]["settings"][0]["type"] = "colour";
  CHECK(outcome(description).code == "unknown_type");
  CHECK(outcome(description).field == "/models/0/settings/0/type");
}

TEST_CASE("default that is missing or does not fit is refused") {
  auto missing = test_description();
  missing["models"][0]["settings"][0].erase("default");
  CHECK(outcome(missing).code == "missing_field");
  CHECK(mentions(outcome(missing), "'rate'"));

  auto outside = test_description();
  outside["models"][0]["settings"][0]["default"] = 0;
  CHECK(outcome(outside).code == "out_of_range");
  CHECK(mentions(outcome(outside), "'rate'"));

  auto unknown = test_description();
  unknown["models"][0]["settings"][1]["default"] = "slow";
  CHECK(outcome(unknown).code == "unknown_choice");
  CHECK(mentions(outcome(unknown), "'mode'"));
}

TEST_CASE("model described twice is refused") {
  auto description = test_description();
  description["models"].push_back(description["models"][0]);
  CHECK(outcome(description).code == "already_exists");
}

TEST_CASE("description with a newer format is refused") {
  auto description = test_description();
  description["format"] = 2;
  CHECK(outcome(description).code == "unsupported_format");
  CHECK(mentions(outcome(description), "format '2'"));
  CHECK(mentions(outcome(description), "format '1'"));
}

TEST_CASE("unknown key of a description is ignored") {
  auto description = test_description();
  description["models"][0]["colour"] = "blue";
  CHECK(outcome(description).code == "accepted");
}

TEST_CASE("broken description is logged and the others are loaded") {
  const auto folder = std::filesystem::temp_directory_path() / "stilltracking-driver-test";
  std::filesystem::remove_all(folder);
  write_file(folder / "good", test_description().dump());
  write_file(folder / "broken", "{");
  logging::start(
      logging::Config{"test", "test-1", logging::ConsoleFormat::automatic, folder / "logs"});

  const auto drivers = driver::load_descriptions(folder);

  CHECK(drivers.size() == 1);
  CHECK(drivers.contains("driver-test"));
  std::ifstream log(folder / "logs" / "test-1.jsonl");
  int refused = 0;
  for (std::string line; std::getline(log, line);) {
    const auto json = nlohmann::json::parse(line);
    if (json.at("event") == "description_refused") {
      ++refused;
      CHECK(json.at("level") == "error");
      CHECK(json.at("path") == (folder / "broken" / "driver.json").string());
    }
  }
  CHECK(refused == 1);
}
