// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "project/open.hpp"

#include <stilltracking/log.hpp>
#include <utility>
#include <variant>

#include "project/create.hpp"
#include "project/project_file.hpp"

namespace stilltracking::project {

namespace {

constexpr logging::Logger logger = logging::Logger{"project"};
constexpr logging::Event project_opened = logging::Event{"project_opened"};
constexpr logging::Event project_created = logging::Event{"project_created"};
constexpr logging::Event project_refused = logging::Event{"project_refused"};
constexpr logging::Event save_failed = logging::Event{"save_failed"};

std::variant<Project, graph::Refusal> load_or_create(const std::filesystem::path& path) {
  auto loaded = load(path);
  const auto* refusal = std::get_if<graph::Refusal>(&loaded);
  if (refusal == nullptr || refusal->code != "file_not_found") {
    return loaded;
  }

  auto created = create_project();
  logger.info(project_created, "new project created", {{"path", path.string()}});
  if (const auto unsaved = save(created, path)) {
    logger.error(save_failed, unsaved->message);
  }
  return created;
}

OpenedProject refused(const std::filesystem::path& path, graph::Refusal problem) {
  logger.error(project_refused, problem.message,
               {{"path", path.string()}, {"code", problem.code}, {"field", problem.field}});
  return OpenedProject{.path = path, .problem = std::move(problem)};
}

}  // namespace

OpenedProject open_project(const std::filesystem::path& path, Drivers drivers) {
  auto loaded = load_or_create(path);
  if (auto* refusal = std::get_if<graph::Refusal>(&loaded)) {
    return refused(path, std::move(*refusal));
  }
  auto& project = std::get<Project>(loaded);

  if (auto refusal = check_sources(project, drivers)) {
    return refused(path, *std::move(refusal));
  }
  auto built = build_graphs(project);
  if (auto* refusal = std::get_if<graph::Refusal>(&built)) {
    return refused(path, std::move(*refusal));
  }

  logger.info(project_opened, "project opened",
              {{"path", path.string()}, {"name", project.name}, {"revision", project.revision}});
  return OpenedProject{.path = path,
                       .project = std::move(project),
                       .graphs = std::get<Graphs>(std::move(built)),
                       .drivers = std::move(drivers)};
}

}  // namespace stilltracking::project
