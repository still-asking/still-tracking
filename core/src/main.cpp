// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include <cstdlib>
#include <exception>
#include <iostream>
#include <stilltracking/log.hpp>

namespace logging = stilltracking::logging;

namespace {
constexpr logging::Event started = logging::Event{"started"};
constexpr logging::Logger logger = logging::Logger{"main"};
}  // namespace

int main() {
  try {
    logging::start(logging::Config{"core", "core-1"});
    logger.info(started, "core started", {{"version", "0.1.0"}});
  } catch (const std::exception& error) {
    std::cerr << error.what();
    return EXIT_FAILURE;
  }
}
