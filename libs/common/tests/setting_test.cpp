// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include <catch2/catch_test_macros.hpp>
#include <stilltracking/setting.hpp>
#include <string>
#include <vector>

namespace {

constexpr double min_rate = 1;
constexpr double max_rate = 50;

const std::vector<stilltracking::SettingDescription>& descriptions() {
  static const std::vector<stilltracking::SettingDescription> list = {
      {.name = "rate",
       .type = stilltracking::SettingType::number,
       .min = min_rate,
       .max = max_rate},
      {.name = "enabled", .type = stilltracking::SettingType::on_off},
      {.name = "mode", .type = stilltracking::SettingType::choice, .choices = {"fast", "precise"}},
      {.name = "label", .type = stilltracking::SettingType::text}};
  return list;
}

// the code of the refusal and the setting at fault, or "accepted"
std::string outcome(const std::string& name, const stilltracking::SettingValue& value) {
  const auto refusal = stilltracking::check_settings(descriptions(), {{name, value}});
  return refusal ? refusal->code + " " + refusal->field : "accepted";
}

}  // namespace

TEST_CASE("setting that fits its description is accepted") {
  // the limits are included
  CHECK(outcome("rate", min_rate) == "accepted");
  CHECK(outcome("rate", max_rate) == "accepted");
  CHECK(outcome("enabled", false) == "accepted");
  CHECK(outcome("mode", std::string("fast")) == "accepted");
  CHECK(outcome("label", std::string("anything")) == "accepted");
}

TEST_CASE("unknown setting is refused") {
  CHECK(outcome("rte", 1.0) == "unknown_setting rte");
}

TEST_CASE("setting of the wrong type is refused") {
  CHECK(outcome("rate", true) == "wrong_type rate");
  CHECK(outcome("enabled", 1.0) == "wrong_type enabled");
  CHECK(outcome("mode", 1.0) == "wrong_type mode");
  CHECK(outcome("label", 1.0) == "wrong_type label");
}

TEST_CASE("setting outside its limits is refused") {
  CHECK(outcome("rate", min_rate - 1) == "out_of_range rate");
  CHECK(outcome("rate", max_rate + 1) == "out_of_range rate");
}

TEST_CASE("choice that is not in the list is refused") {
  CHECK(outcome("mode", std::string("slow")) == "unknown_choice mode");
}
