// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "project/project_file.hpp"

#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <system_error>

#include "project/project_json.hpp"

namespace stilltracking::project {

namespace {

// returns once the text is on the disk itself, and not only in the memory of the system
std::error_code write_to_disk(const std::filesystem::path& path, const std::string& text) {
  const std::unique_ptr<std::FILE, int (*)(std::FILE*)> file(std::fopen(path.c_str(), "w"),
                                                             &std::fclose);
  const bool written = file != nullptr &&
                       std::fwrite(text.data(), 1, text.size(), file.get()) == text.size() &&
                       std::fflush(file.get()) == 0 && fsync(fileno(file.get())) == 0;
  return written ? std::error_code{} : std::error_code(errno, std::generic_category());
}

}  // namespace

std::variant<Project, graph::Refusal> load(const std::filesystem::path& path) {
  std::error_code error;
  if (std::filesystem::status(path, error).type() == std::filesystem::file_type::not_found) {
    return graph::Refusal{.code = "file_not_found",
                          .message = std::format("file '{}' does not exist", path.string()),
                          .field = ""};
  }

  std::ifstream file(path);
  if (!file || !std::filesystem::is_regular_file(path, error)) {
    return graph::Refusal{.code = "unreadable_file",
                          .message = std::format("file '{}' could not be read", path.string()),
                          .field = ""};
  }
  const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  return read(text);
}

std::optional<graph::Refusal> save(const Project& project, const std::filesystem::path& path) {
  std::filesystem::path temporary = path;
  temporary += ".tmp";

  std::error_code error = write_to_disk(temporary, write(project));
  if (!error) {
    // replaces the file in one go, so it is never half written
    std::filesystem::rename(temporary, path, error);
  }
  if (error) {
    return graph::Refusal{
        .code = "unwritable_file",
        .message = std::format("file '{}' could not be saved: {}", path.string(), error.message()),
        .field = ""};
  }
  return std::nullopt;
}

}  // namespace stilltracking::project
