// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <stilltracking/driver_messages.hpp>
#include <stilltracking/refusal.hpp>
#include <string>
#include <variant>

namespace driver = stilltracking::driver;

namespace {

// the refusal of this message, or one with the code "accepted"
stilltracking::Refusal outcome(const std::string& text) {
  const auto result = driver::read_driver_message(text);
  const auto* refusal = std::get_if<stilltracking::Refusal>(&result);
  return refusal == nullptr ? stilltracking::Refusal{.code = "accepted", .message = "", .field = ""}
                            : *refusal;
}

}  // namespace

TEST_CASE("message of a driver is the same once read") {
  const driver::DriverMessage message = GENERATE(
      driver::DriverMessage{
          driver::ConnectRequest{.token = "key",
                                 .program = "driver-test",
                                 .version = "0.1.0",
                                 .devices = {{.key = "TEST-0001", .model = "test-model"}}}},
      driver::DriverMessage{driver::SettingsResult{
          .request = 1,
          .device = "TEST-0001",
          .applied = {{"rate", 1.0}, {"filter", true}, {"mode", std::string("fast")}},
          .rejected = {{.name = "size", .reason = "out_of_range", .message = "too large"}}}},
      driver::DriverMessage{
          driver::Health{.device = "TEST-0001",
                         .connection = driver::ConnectionState::connected,
                         .streams = {{.key = "detections", .rate = 1.0, .lost = 2}},
                         .errors = {{.code = "too_hot", .message = "the device is too hot"}}}});

  const auto result = driver::read_driver_message(driver::write(message));

  const auto* read = std::get_if<driver::DriverMessage>(&result);
  REQUIRE(read != nullptr);
  CHECK(*read == message);
}

TEST_CASE("message of the core is the same once read") {
  const driver::CoreMessage message = GENERATE(
      driver::CoreMessage{driver::Accepted{
          .core = "0.1.0",
          .devices = {{.key = "TEST-0001", .streams = {{.key = "detections", .number = 1}}}}}},
      driver::CoreMessage{driver::Refused{.reason = "wrong_token", .message = "wrong driver key"}},
      driver::CoreMessage{
          driver::SettingsRequest{.request = 1, .device = "TEST-0001", .values = {{"rate", 1.0}}}});

  const auto result = driver::read_core_message(driver::write(message));

  const auto* read = std::get_if<driver::CoreMessage>(&result);
  REQUIRE(read != nullptr);
  CHECK(*read == message);
}

TEST_CASE("unknown key of a message is ignored") {
  CHECK(outcome(R"({ "type": "health", "device": "TEST-0001", "connection": "connected",
                     "unknown": 1 })")
            .code == "accepted");
}

TEST_CASE("message with a missing or wrong field is refused with its place") {
  const auto missing = outcome(R"({ "type": "health", "connection": "connected" })");
  CHECK(missing.code == "missing_field");
  CHECK(missing.field == "/device");

  const auto wrong = outcome(R"({ "type": "connect", "protocol": 1, "token": "key",
                                  "program": "driver-test", "version": "0.1.0",
                                  "devices": [{ "key": 1, "model": "test-model" }] })");
  CHECK(wrong.code == "wrong_type");
  CHECK(wrong.field == "/devices/0/key");
}

TEST_CASE("unknown type of message is refused with its name") {
  const auto refusal = outcome(R"({ "type": "other" })");
  CHECK(refusal.code == "unknown_message");
  CHECK(refusal.message == "'other' is not a known type of message");
}

TEST_CASE("connection with another protocol is refused with both versions") {
  // nothing else is there, so the protocol is checked first
  const auto refusal = outcome(R"({ "type": "connect", "protocol": 2 })");
  CHECK(refusal.code == "unsupported_protocol");
  CHECK(refusal.message == "the other program uses protocol 2, and this one uses protocol 1");
}
