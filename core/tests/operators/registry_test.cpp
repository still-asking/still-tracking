// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "operators/registry.hpp"

#include <catch2/catch_test_macros.hpp>
#include <set>
#include <string>

#include "graph/graph.hpp"

namespace graph = stilltracking::graph;
namespace operators = stilltracking::operators;

TEST_CASE("registry creates the operator of a type") {
  const auto node = operators::create("translate").value_or(graph::Node{});

  CHECK(node.description.type == "translate");
  CHECK(node.instance != nullptr);
}

TEST_CASE("registry creates nothing for an unknown type") {
  CHECK_FALSE(operators::create("unknown").has_value());
}

// goes through the whole list, so a new operator is checked without a new test
TEST_CASE("registry only holds complete operators") {
  std::set<std::string> types;
  for (const auto& registered : operators::registry()) {
    const auto& description = registered.description;
    CAPTURE(description.type);
    CHECK_FALSE(description.type.empty());
    // two operators can't have the same type
    CHECK(types.insert(description.type).second);

    for (const auto& setting : description.settings) {
      CAPTURE(setting.name);
      CHECK(setting.default_value.has_value());
    }
  }
}
