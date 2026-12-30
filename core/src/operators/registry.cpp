// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "operators/registry.hpp"

#include <algorithm>
#include <utility>

#include "graph/setting.hpp"
#include "operators/translate.hpp"

namespace stilltracking::operators {

namespace {

template <typename T>
RegisteredOperator entry() {
  return {.description = T::description(),
          .create = []() -> std::shared_ptr<graph::Operator> { return std::make_shared<T>(); }};
}

graph::Settings default_settings(const graph::OperatorDescription& description) {
  graph::Settings settings;
  for (const auto& setting : description.settings) {
    if (setting.default_value) {
      settings.emplace(setting.name, *setting.default_value);
    }
  }
  return settings;
}

}  // namespace

const std::vector<RegisteredOperator>& registry() {
  // the list: one line per operator
  static const std::vector<RegisteredOperator> operators = {
      entry<Translate>(),
  };
  return operators;
}

std::optional<graph::Node> create(const std::string& type) {
  const auto found = std::ranges::find_if(
      registry(), [&](const auto& registered) { return registered.description.type == type; });
  if (found == registry().end()) {
    return std::nullopt;
  }

  auto instance = found->create();
  instance->on_settings(default_settings(found->description));
  return graph::Node{.description = found->description, .instance = std::move(instance)};
}

}  // namespace stilltracking::operators
