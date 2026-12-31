// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "project/open.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <string>
#include <variant>

#include "graph/refusal.hpp"
#include "project/command.hpp"
#include "project/project_json.hpp"
#include "project/running_project.hpp"
#include "test_folder.hpp"

namespace graph = stilltracking::graph;
namespace project = stilltracking::project;

TEST_CASE("open with no file creates and saves a new project") {
  const TestFolder folder;
  const auto path = folder.file("project.json");

  const auto opened = project::open_project(path);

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

  project::RunningProject running(project::open_project(path));
  const auto result =
      running.execute({.revision = 0, .change = project::RenameProject{.name = "Renamed"}}, "test");

  const auto* refusal = std::get_if<graph::Refusal>(&result);
  REQUIRE(refusal != nullptr);
  CHECK(refusal->code == "project_not_loaded");
  CHECK(read_text(path) == text);
}
