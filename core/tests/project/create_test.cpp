// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "project/create.hpp"

#include <catch2/catch_test_macros.hpp>
#include <string>

namespace project = stilltracking::project;

TEST_CASE("new project has one space and new identifiers") {
  const auto first = project::create_project();
  const auto second = project::create_project();

  CHECK(first.revision == 0);
  REQUIRE(first.spaces.size() == 1);
  CHECK(first.id != first.spaces.front().id);
  CHECK(first.id != second.id);
}

TEST_CASE("identifier has 12 characters of the alphabet") {
  constexpr std::size_t length = 12;
  const std::string id = project::create_identifier();

  CHECK(id.size() == length);
  CHECK(id.find_first_not_of("346789ABCDEFGHJKLMNPQRTUVWXYabcdefghijkmnpqrtwxyz") ==
        std::string::npos);
}
