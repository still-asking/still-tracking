// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "project/open.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <string>
#include <variant>

#include "devices/connected_devices.hpp"
#include "graph/refusal.hpp"
#include "project/command.hpp"
#include "project/project_json.hpp"
#include "project/running_project.hpp"
#include "test_drivers.hpp"
#include "test_folder.hpp"

namespace graph = stilltracking::graph;
namespace project = stilltracking::project;

TEST_CASE("open with no file creates and saves a new project") {
  const TestFolder folder;
  const auto path = folder.file("project.json");

  const auto opened = project::open_project(path, test_drivers());

  CHECK_FALSE(opened.problem.has_value());
  CHECK(opened.graphs.size() == 1);
  CHECK(read_text(path) == project::write(opened.project));
}

TEST_CASE("open with a file that cannot be used refuses every command and keeps the file") {
  // the first is not JSON. the second is, but its operator type does not exist
  const std::string text = GENERATE(std::string("not a project"), std::string(R"({
    "format": 1, "revision": 0, "id": "project", "name": "Test project",
    "spaces": [{
      "id": "space", "name": "Space",
      "operators": [
        { "id": "first", "name": "First", "type": "unknown", "canvas": { "x": 0, "y": 0 } }
      ]
    }]
  })"));
  const TestFolder folder;
  const auto path = folder.file("project.json");
  write_text(path, text);

  const stilltracking::devices::ConnectedDevices connected{test_drivers()};
  project::RunningProject running(project::open_project(path, test_drivers()), connected);
  const auto result =
      running.execute({.revision = 0, .change = project::RenameProject{.name = "Renamed"}}, "test");

  const auto* refusal = std::get_if<graph::Refusal>(&result);
  REQUIRE(refusal != nullptr);
  CHECK(refusal->code == "project_not_loaded");
  CHECK(read_text(path) == text);
}

TEST_CASE("open refuses a source that does not fit its driver and says where") {
  const auto [model, speed, code, field] =
      GENERATE(table<std::string, std::string, std::string, std::string>({
          {"unknown", "1", "unknown_model", "/spaces/0/sources/0/model/key"},
          {"sim-detector", "true", "wrong_type", "/spaces/0/sources/0/settings/speed"},
      }));
  const TestFolder folder;
  const auto path = folder.file("project.json");
  write_text(path, R"({
    "format": 1, "revision": 0, "id": "project", "name": "Test project",
    "spaces": [{
      "id": "space", "name": "Space",
      "sources": [{
        "id": "source", "name": "Source", "type": "detections", "canvas": { "x": 0, "y": 0 },
        "model": { "program": "driver-sim", "key": ")" +
                       model + R"(" },
        "settings": { "speed": )" +
                       speed + R"( }
      }]
    }]
  })");

  const auto opened = project::open_project(path, test_drivers());

  const auto problem = opened.problem.value_or(graph::Refusal{});
  CHECK(problem.code == code);
  CHECK(problem.field == field);
}

TEST_CASE("open refuses two sources on the same stream and says where") {
  const std::string source = R"("name": "Source", "type": "detections",
    "canvas": { "x": 0, "y": 0 },
    "model": { "program": "driver-sim", "key": "sim-detector" },
    "device": { "program": "driver-sim", "key": "SIM-0001", "stream": "detections" })";
  const TestFolder folder;
  const auto path = folder.file("project.json");
  // in two spaces, because the rule is for the whole project
  write_text(path, R"({
    "format": 1, "revision": 0, "id": "project", "name": "Test project",
    "spaces": [
      { "id": "space-1", "name": "Space 1", "sources": [{ "id": "source-1", )" +
                       source + R"( }] },
      { "id": "space-2", "name": "Space 2", "sources": [{ "id": "source-2", )" +
                       source + R"( }] }
    ]
  })");

  const auto opened = project::open_project(path, test_drivers());

  const auto problem = opened.problem.value_or(graph::Refusal{});
  CHECK(problem.code == "stream_already_used");
  CHECK(problem.field == "/spaces/0/sources/0/device/stream");
  CHECK(problem.message.find("source-2") != std::string::npos);
}
