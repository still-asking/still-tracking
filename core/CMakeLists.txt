# SPDX-FileCopyrightText: 2026 Still Asking SAS
# SPDX-FileContributor: Nicolas Désilles
#
# SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

add_executable(stilltracking-core src/main.cpp)
target_link_libraries(stilltracking-core PRIVATE stilltracking-project)

find_package(nanoid CONFIG REQUIRED)

add_library(stilltracking-config STATIC src/config/config.cpp src/config/driver_key.cpp)
target_include_directories(stilltracking-config PUBLIC src)
target_link_libraries(stilltracking-config
  PUBLIC stilltracking-common
  PRIVATE stilltracking-log nanoid::nanoid)

add_library(stilltracking-graph STATIC
  src/graph/graph.cpp
  src/graph/inbox.cpp
  src/graph/live_scheduler.cpp
  src/graph/message.cpp
  src/graph/replay_scheduler.cpp
  src/graph/scheduling.cpp)
target_include_directories(stilltracking-graph PUBLIC src)
target_link_libraries(stilltracking-graph
  PUBLIC stilltracking-common stilltracking-messages
  PRIVATE stilltracking-log)

add_library(stilltracking-operators STATIC
  src/operators/registry.cpp
  src/operators/translate.cpp)
target_link_libraries(stilltracking-operators PUBLIC stilltracking-graph)

find_package(httplib CONFIG REQUIRED)

# the drivers and their devices that are connected now
add_library(stilltracking-devices STATIC
  src/devices/connected_devices.cpp
  src/devices/driver_server.cpp)
target_link_libraries(stilltracking-devices
  PUBLIC stilltracking-config stilltracking-driver
  PRIVATE httplib::httplib)

find_package(Eigen3 CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

add_library(stilltracking-project STATIC
  src/project/build.cpp
  src/project/create.cpp
  src/project/open.cpp
  src/project/project_file.cpp
  src/project/project_json.cpp
  src/project/running_project.cpp
  src/project/source.cpp
  src/project/to_space.cpp)
target_link_libraries(stilltracking-project
  PUBLIC stilltracking-devices stilltracking-driver stilltracking-graph stilltracking-log
    nlohmann_json::nlohmann_json
  PRIVATE stilltracking-operators nanoid::nanoid Eigen3::Eigen)

add_subdirectory(tests)
