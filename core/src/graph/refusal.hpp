// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <string>

namespace stilltracking::graph {

struct Refusal {
  std::string code;
  std::string message;
  std::string field;
};

}  // namespace stilltracking::graph
