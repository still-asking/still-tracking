// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include <csignal>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <span>
#include <stilltracking/driver_description.hpp>
#include <stilltracking/log.hpp>
#include <stilltracking/refusal.hpp>
#include <variant>

#include "config/config.hpp"
#include "config/driver_key.hpp"
#include "devices/connected_devices.hpp"
#include "devices/driver_server.hpp"
#include "project/open.hpp"
#include "project/running_project.hpp"
#include "version.hpp"

namespace config = stilltracking::config;
namespace devices = stilltracking::devices;
namespace driver = stilltracking::driver;
namespace logging = stilltracking::logging;
namespace project = stilltracking::project;

namespace {
constexpr logging::Event started = logging::Event{"started"};
constexpr logging::Event not_started = logging::Event{"not_started"};
constexpr logging::Event stopping = logging::Event{"stopping"};
constexpr logging::Logger logger = logging::Logger{"main"};

// Ctrl+C, and the stop of a container. blocked in every thread, so that they wake up sigwait in
// main instead of killing the program. main then returns, and the destructors stop all the threads
sigset_t block_stop_signals() {
  sigset_t signals = {};
  sigemptyset(&signals);
  sigaddset(&signals, SIGINT);
  sigaddset(&signals, SIGTERM);
  pthread_sigmask(SIG_BLOCK, &signals, nullptr);
  return signals;
}

int stop_with(const stilltracking::Refusal& refusal, const std::filesystem::path& path) {
  logger.error(not_started, refusal.message,
               {{"path", path.string()}, {"code", refusal.code}, {"field", refusal.field}});
  return EXIT_FAILURE;
}
}  // namespace

// the only argument is the configuration file
int main(int argc, char** argv) {
  try {
    const sigset_t stop_signals = block_stop_signals();
    logging::start(logging::Config{"core", "core-1"});
    logger.info(started, "core started", {{"version", stilltracking::core_version}});

    const std::span arguments(argv, static_cast<std::size_t>(argc));
    const std::filesystem::path path = arguments.size() > 1 ? arguments[1] : "core.json";
    const auto opened = config::open_config(path);
    if (const auto* refusal = std::get_if<stilltracking::Refusal>(&opened)) {
      return stop_with(*refusal, path);
    }
    const auto& configuration = std::get<config::Config>(opened);
    const auto key = config::open_driver_key(configuration.driver_key);
    if (const auto* refusal = std::get_if<stilltracking::Refusal>(&key)) {
      return stop_with(*refusal, configuration.driver_key);
    }

    const auto drivers = driver::load_descriptions(configuration.drivers);
    devices::ConnectedDevices connected_devices(drivers);
    project::RunningProject running(project::open_project(configuration.project, drivers),
                                    connected_devices);
    devices::DriverServer driver_server(
        configuration.driver_address, std::get<config::DriverKey>(key), connected_devices,
        [&](const driver::ConnectRequest& request) { running.on_driver_connected(request); },
        [&](std::span<const std::uint8_t> message) { return running.on_driver_data(message); });
    if (const auto refusal = driver_server.start()) {
      return stop_with(*refusal, path);
    }

    int signal = 0;
    sigwait(&stop_signals, &signal);
    logger.info(stopping, "core is stopping");
  } catch (const std::exception& error) {
    std::cerr << error.what();
    return EXIT_FAILURE;
  }
}
