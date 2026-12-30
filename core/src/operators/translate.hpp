// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <types_generated.h>

#include <string_view>

#include "graph/message.hpp"
#include "graph/operator.hpp"
#include "graph/setting.hpp"

namespace stilltracking::operators {
class Translate : public graph::Operator {
 private:
  double x_ = 0;
  double y_ = 0;
  double z_ = 0;

 public:
  static graph::OperatorDescription description();

  void on_settings(const graph::Settings& settings) override;

  std::vector<graph::Result> on_data(std::string_view /*input*/,
                                     const graph::MessagePtr& message) override;
};
}  // namespace stilltracking::operators
