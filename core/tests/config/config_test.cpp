// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "config/config.hpp"

#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <filesystem>
#include <stilltracking/refusal.hpp>
#include <string>
#include <variant>

#include "config/driver_key.hpp"
#include "test_folder.hpp"

namespace config = stilltracking::config;

TEST_CASE("open with no file creates the configuration and keeps it") {
  const TestFolder folder;
  const auto path = folder.file("core.json");

  const auto result = config::open_config(path);

  const auto* opened = std::get_if<config::Config>(&result);
  REQUIRE(opened != nullptr);
  CHECK(opened->project == folder.file("project.json"));
  CHECK(opened->drivers == folder.file("drivers"));
  CHECK(opened->driver_key == folder.file("driver.key"));
  CHECK(opened->driver_address.host == "127.0.0.1");
  CHECK(opened->driver_address.port == config::default_driver_port);

  const std::string created = read_text(path);
  CHECK(std::holds_alternative<config::Config>(config::open_config(path)));
  CHECK(read_text(path) == created);
}

TEST_CASE("configuration with an error is refused with its place") {
  const TestFolder folder;
  const auto path = folder.file("core.json");
  write_text(path, R"({ "format": 1, "project": "project.json", "drivers": "drivers",
                        "driver_key": "driver.key",
                        "driver_address": { "host": "127.0.0.1", "port": 70000 } })");

  const auto result = config::open_config(path);

  const auto* refusal = std::get_if<stilltracking::Refusal>(&result);
  REQUIRE(refusal != nullptr);
  CHECK(refusal->code == "wrong_type");
  CHECK(refusal->field == "/driver_address/port");
}

TEST_CASE("open with no key creates one that only the user can read, and keeps it") {
  using std::filesystem::perms;
  const TestFolder folder;
  const auto path = folder.file("driver.key");

  const auto created = config::open_driver_key(path);
  const auto opened = config::open_driver_key(path);
  const auto other = config::open_driver_key(folder.file("other.key"));

  REQUIRE(std::holds_alternative<config::DriverKey>(created));
  REQUIRE(std::holds_alternative<config::DriverKey>(opened));
  REQUIRE(std::holds_alternative<config::DriverKey>(other));
  const auto key = std::get<config::DriverKey>(created).value;
  constexpr std::size_t key_length = 43;
  CHECK(key.size() == key_length);
  CHECK(std::get<config::DriverKey>(opened).value == key);
  CHECK(std::get<config::DriverKey>(other).value != key);
  CHECK(std::filesystem::status(path).permissions() == (perms::owner_read | perms::owner_write));
}
