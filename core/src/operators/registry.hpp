// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "graph/graph.hpp"
#include "graph/operator.hpp"
#include "graph/setting.hpp"

namespace stilltracking::operators {

struct RegisteredOperator {
  graph::OperatorDescription description;
  std::shared_ptr<graph::Operator> (*create)() = nullptr;
};

// every operator that a project can use
const std::vector<RegisteredOperator>& registry();

// empty if the type is unknown
std::vector<graph::SettingDescription> settings_of(const std::string& type);

// a new operator with its default settings, ready to add to a graph. nothing if the type is unknown
std::optional<graph::Node> create(const std::string& type);

}  // namespace stilltracking::operators
