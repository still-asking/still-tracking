// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <atomic>
#include <optional>
#include <stilltracking/refusal.hpp>

#include "config.hpp"

namespace stilltracking::drivers::sim {

// connects to the core and sends detections until the connection ends, or until stop.
// returns why the connection was not possible
std::optional<Refusal> run_connection(const Config& config, const std::atomic<bool>& stop);

}  // namespace stilltracking::drivers::sim
