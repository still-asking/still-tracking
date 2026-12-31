// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "project/project_file.hpp"

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <variant>

#include "graph/refusal.hpp"
#include "project/create.hpp"
#include "project/project.hpp"
#include "project/project_json.hpp"

namespace graph = stilltracking::graph;
namespace project = stilltracking::project;

namespace {

// a new folder for each test, deleted at its end
class TestFolder {
 private:
  std::filesystem::path path_ =
      std::filesystem::temp_directory_path() / ("stilltracking-" + project::create_identifier());

 public:
  TestFolder() {
    std::filesystem::create_directory(path_);
  }
  TestFolder(const TestFolder&) = delete;
  TestFolder& operator=(const TestFolder&) = delete;
  TestFolder(TestFolder&&) = delete;
  TestFolder& operator=(TestFolder&&) = delete;
  ~TestFolder() {
    std::error_code ignored;
    std::filesystem::remove_all(path_, ignored);
  }

  std::filesystem::path file(const std::string& name) const {
    return path_ / name;
  }
};

void write_text(const std::filesystem::path& path, const std::string& text) {
  std::ofstream(path) << text;
}

std::string read_text(const std::filesystem::path& path) {
  std::ifstream file(path);
  return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

// the text of the loaded project, or the code of the refusal
std::string load_outcome(const std::filesystem::path& path) {
  const auto result = project::load(path);
  if (const auto* refusal = std::get_if<graph::Refusal>(&result)) {
    return refusal->code;
  }
  return project::write(std::get<project::Project>(result));
}

}  // namespace

TEST_CASE("saved project is the same once loaded") {
  const TestFolder folder;
  const auto saved = project::create_project();

  REQUIRE_FALSE(project::save(saved, folder.file("project.json")).has_value());
  CHECK(load_outcome(folder.file("project.json")) == project::write(saved));
}

TEST_CASE("save replaces the file and leaves no temporary file") {
  const TestFolder folder;
  const auto second = project::create_project();

  REQUIRE_FALSE(project::save(project::create_project(), folder.file("project.json")).has_value());
  REQUIRE_FALSE(project::save(second, folder.file("project.json")).has_value());
  CHECK(load_outcome(folder.file("project.json")) == project::write(second));
  CHECK_FALSE(std::filesystem::exists(folder.file("project.json.tmp")));
}

TEST_CASE("temporary file left by a crash changes nothing") {
  const TestFolder folder;
  const auto first = project::create_project();
  const auto second = project::create_project();
  REQUIRE_FALSE(project::save(first, folder.file("project.json")).has_value());
  write_text(folder.file("project.json.tmp"), "{ half a proj");

  CHECK(load_outcome(folder.file("project.json")) == project::write(first));
  REQUIRE_FALSE(project::save(second, folder.file("project.json")).has_value());
  CHECK(load_outcome(folder.file("project.json")) == project::write(second));
}

TEST_CASE("save into a missing folder is refused") {
  const TestFolder folder;

  const auto refusal =
      project::save(project::create_project(), folder.file("missing/project.json"));

  CHECK(refusal.value_or(graph::Refusal{}).code == "unwritable_file");
}

TEST_CASE("load of a missing file is refused with its own code") {
  const TestFolder folder;

  CHECK(load_outcome(folder.file("project.json")) == "file_not_found");
}

TEST_CASE("load of a damaged file is refused and does not touch the file") {
  const TestFolder folder;
  const std::string damaged = "{ half a proj";
  write_text(folder.file("project.json"), damaged);

  CHECK(load_outcome(folder.file("project.json")) == "invalid_json");
  CHECK(read_text(folder.file("project.json")) == damaged);
}
