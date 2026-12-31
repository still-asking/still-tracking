// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "project/project_json.hpp"

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <string>
#include <string_view>
#include <variant>

#include "graph/graph.hpp"
#include "graph/message.hpp"
#include "graph/setting.hpp"
#include "project/project.hpp"

namespace graph = stilltracking::graph;
namespace project = stilltracking::project;

namespace {

constexpr std::string_view complete_project = R"({
  "format": 1,
  "revision": 42,
  "id": "Hk3TqWx9mNpR",
  "name": "Test Project",
  "spaces": [
    {
      "id": "t6YbNc4RwQxE",
      "name": "Main room",
      "regions": [
        {
          "id": "m8KpWd3TgHxR",
          "name": "Floor"
        }
      ],
      "sources": [
        {
          "id": "p4GtYn8RwKxE",
          "name": "Test target",
          "type": "detections",
          "canvas": {
            "x": 40,
            "y": 120
          },
          "model": {
            "program": "driver-sim",
            "key": "sim-targets"
          },
          "pose": {
            "position": [
              0,
              1.5,
              0
            ],
            "rotation": [
              0,
              0,
              0,
              1
            ]
          },
          "device": {
            "program": "driver-sim",
            "key": "SIM-0001",
            "stream": "targets"
          },
          "settings": {
            "rate": 25
          }
        }
      ],
      "operators": [
        {
          "id": "c7RxNq4WmTpH",
          "name": "Move up",
          "comment": "the sensor is on a 20 cm base",
          "type": "translate",
          "canvas": {
            "x": 320,
            "y": -60
          },
          "settings": {
            "enabled": true,
            "label": "base",
            "z": 0.2
          }
        }
      ],
      "connections": [
        {
          "from": "p4GtYn8RwKxE",
          "to": "c7RxNq4WmTpH",
          "input": "detections"
        }
      ]
    }
  ]
}
)";

// a project with one source that has only the required fields
constexpr std::string_view unplaced_source = R"({
  "format": 1,
  "revision": 0,
  "id": "Hk3TqWx9mNpR",
  "name": "Test Project",
  "spaces": [
    {
      "id": "t6YbNc4RwQxE",
      "name": "Main room",
      "sources": [
        {
          "id": "p4GtYn8RwKxE",
          "name": "Test target",
          "type": "detections",
          "canvas": {
            "x": 0,
            "y": 0
          },
          "model": {
            "program": "driver-sim",
            "key": "sim-targets"
          }
        }
      ]
    }
  ]
}
)";

// the numbers of the complete project
constexpr double height = 1.5;
constexpr double rate = 25;
constexpr double offset = 0.2;
constexpr project::CanvasPosition source_canvas{.x = 40, .y = 120};
constexpr project::CanvasPosition operator_canvas{.x = 320, .y = -60};

project::Project read_valid(std::string_view text) {
  const auto result = project::read(text);
  if (const auto* refusal = std::get_if<graph::Refusal>(&result)) {
    FAIL(refusal->message);
  }
  return std::get<project::Project>(result);
}

graph::Refusal read_refused(std::string_view text) {
  const auto result = project::read(text);
  REQUIRE(std::holds_alternative<graph::Refusal>(result));
  return std::get<graph::Refusal>(result);
}

// the complete project with one piece of its text replaced
std::string with_change(std::string_view old_text, std::string_view new_text) {
  std::string text(complete_project);
  const auto position = text.find(old_text);
  REQUIRE(position != std::string::npos);
  return text.replace(position, old_text.size(), new_text);
}

bool contains(const std::string& text, std::string_view part) {
  return text.find(part) != std::string::npos;
}

}  // namespace

TEST_CASE("project read from its text has every value") {
  const auto read = read_valid(complete_project);

  CHECK(read.revision == 42);
  CHECK(read.id == "Hk3TqWx9mNpR");
  CHECK(read.name == "Test Project");
  REQUIRE(read.spaces.size() == 1);

  const auto& space = read.spaces.front();
  CHECK(space.id == "t6YbNc4RwQxE");
  CHECK(space.name == "Main room");

  REQUIRE(space.regions.size() == 1);
  CHECK(space.regions.front().id == "m8KpWd3TgHxR");
  CHECK(space.regions.front().name == "Floor");

  REQUIRE(space.sources.size() == 1);
  const auto& source = space.sources.front();
  CHECK(source.id == "p4GtYn8RwKxE");
  CHECK(source.name == "Test target");
  CHECK(source.type == graph::DataType::detections);
  CHECK(source.canvas == source_canvas);
  CHECK(source.model.program == "driver-sim");
  CHECK(source.model.key == "sim-targets");
  const auto pose = source.pose.value_or(project::Pose{});
  CHECK(pose.position == std::array<double, 3>{0, height, 0});
  CHECK(pose.rotation == std::array<double, 4>{0, 0, 0, 1});
  const auto device = source.device.value_or(project::DeviceLink{});
  CHECK(device.program == "driver-sim");
  CHECK(device.key == "SIM-0001");
  CHECK(device.stream == "targets");
  CHECK(source.settings == graph::Settings{{"rate", rate}});

  REQUIRE(space.operators.size() == 1);
  const auto& translate = space.operators.front();
  CHECK(translate.id == "c7RxNq4WmTpH");
  CHECK(translate.name == "Move up");
  CHECK(translate.comment == "the sensor is on a 20 cm base");
  CHECK(translate.type == "translate");
  CHECK(translate.canvas == operator_canvas);
  CHECK(translate.settings ==
        graph::Settings{{"enabled", true}, {"label", std::string("base")}, {"z", offset}});

  REQUIRE(space.connections.size() == 1);
  const auto& connection = space.connections.front();
  CHECK(connection.from == "p4GtYn8RwKxE");
  CHECK(connection.output.empty());
  CHECK(connection.to == "c7RxNq4WmTpH");
  CHECK(connection.input == "detections");
}

// the same text means the same project, and also that Git shows no change
TEST_CASE("project written after reading gives the same text") {
  CHECK(project::write(read_valid(complete_project)) == complete_project);
}

TEST_CASE("source with no pose or device keeps them empty and out of the file") {
  const auto read = read_valid(unplaced_source);

  const auto& source = read.spaces.at(0).sources.at(0);
  CHECK_FALSE(source.pose.has_value());
  CHECK_FALSE(source.device.has_value());
  CHECK(project::write(read) == unplaced_source);
}

TEST_CASE("text that is not valid JSON is refused with its line") {
  // line 3 has no value
  const auto refusal = read_refused(with_change("42", ""));

  CHECK(refusal.code == "invalid_json");
  CHECK(contains(refusal.message, "line 3"));
}

TEST_CASE("missing field is refused with its place") {
  const auto refusal = read_refused(with_change(R"("name": "Test target",)", ""));

  CHECK(refusal.code == "missing_field");
  CHECK(refusal.field == "/spaces/0/sources/0/name");
  CHECK(contains(refusal.message, refusal.field));
}

TEST_CASE("operator with no canvas position is refused") {
  // an unknown key is ignored, so the position is missing
  const auto refusal = read_refused(with_change(R"("type": "translate",
          "canvas")",
                                                R"("type": "translate",
          "other")"));

  CHECK(refusal.code == "missing_field");
  CHECK(refusal.field == "/spaces/0/operators/0/canvas");
}

TEST_CASE("field of the wrong type is refused with its place") {
  const auto refusal = read_refused(with_change("1.5", R"("high")"));

  CHECK(refusal.code == "wrong_type");
  CHECK(refusal.field == "/spaces/0/sources/0/pose/position/1");
  CHECK(contains(refusal.message, refusal.field));
}

TEST_CASE("newer format is refused with both versions") {
  const auto refusal = read_refused(with_change(R"("format": 1)", R"("format": 2)"));

  CHECK(refusal.code == "unsupported_format");
  CHECK(contains(refusal.message, "'2'"));
  CHECK(contains(refusal.message, "'1'"));
}

TEST_CASE("unknown key is ignored") {
  const auto read = read_valid(
      with_change(R"("name": "Test Project",)", R"("name": "Test Project", "colour": "blue",)"));

  CHECK(project::write(read) == complete_project);
}
