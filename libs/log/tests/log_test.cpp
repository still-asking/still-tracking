// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <stilltracking/log.hpp>
#include <string>

namespace logging = stilltracking::logging;

namespace {
constexpr logging::Event test_event = logging::Event{"test_event"};
constexpr logging::Logger logger = logging::Logger{"test_module"};
}  // namespace

TEST_CASE("log to a file and read back works") {
  std::filesystem::path test_path =
      std::filesystem::temp_directory_path() / "stilltracking-log-test";
  std::filesystem::remove_all(test_path);

  logging::start(logging::Config{"test", "test-1", logging::ConsoleFormat::automatic, test_path});

  // logging one test line
  logger.warn(test_event, "this is a warning, and a \"quoted\" message",
              {{"test_key", "test_value"}});

  // retrieving the line
  std::ifstream ifs;
  ifs.open(test_path / "test-1.jsonl", std::ifstream::in);
  std::string line;
  REQUIRE(std::getline(ifs, line));
  nlohmann::json json = nlohmann::json::parse(line);

  // checks
  CHECK(json.at("t").is_string());
  CHECK(json.at("mono").is_number());
  CHECK(json.at("level") == "warn");
  CHECK(json.at("program") == "test");
  CHECK(json.at("instance") == "test-1");
  CHECK(json.at("module") == "test_module");
  CHECK(json.at("event") == "test_event");
  CHECK(json.at("msg") == "this is a warning, and a \"quoted\" message");
  CHECK(json.at("test_key") == "test_value");
}
