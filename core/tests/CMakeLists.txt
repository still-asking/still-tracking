# SPDX-FileCopyrightText: 2026 Still Asking SAS
# SPDX-FileContributor: Nicolas Désilles
#
# SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

find_package(Catch2 3 CONFIG REQUIRED)

include(Catch)

# one program for each area, so that the name of each test starts with its area
add_executable(stilltracking-config-tests config/config_test.cpp)
target_include_directories(stilltracking-config-tests PRIVATE project)
target_link_libraries(stilltracking-config-tests
  PRIVATE Catch2::Catch2WithMain stilltracking-project)
catch_discover_tests(stilltracking-config-tests TEST_PREFIX "config: ")

add_executable(stilltracking-devices-tests
  devices/driver_server_test.cpp
  devices/linked_source_test.cpp)
target_include_directories(stilltracking-devices-tests PRIVATE project)
target_link_libraries(stilltracking-devices-tests
  PRIVATE Catch2::Catch2WithMain httplib::httplib stilltracking-project)
# one test starts the real simulated driver
add_dependencies(stilltracking-devices-tests stilltracking-driver-sim)
target_compile_definitions(stilltracking-devices-tests
  PRIVATE DRIVER_SIM="$<TARGET_FILE:stilltracking-driver-sim>")
catch_discover_tests(stilltracking-devices-tests TEST_PREFIX "devices: ")

add_executable(stilltracking-graph-tests
  graph/graph_test.cpp
  graph/inbox_test.cpp
  graph/live_scheduler_test.cpp
  graph/replay_scheduler_test.cpp)
target_link_libraries(stilltracking-graph-tests
  PRIVATE Catch2::Catch2WithMain stilltracking-operators)
catch_discover_tests(stilltracking-graph-tests TEST_PREFIX "graph: ")

add_executable(stilltracking-operators-tests
  operators/registry_test.cpp
  operators/translate_test.cpp)
target_link_libraries(stilltracking-operators-tests
  PRIVATE Catch2::Catch2WithMain stilltracking-operators)
catch_discover_tests(stilltracking-operators-tests TEST_PREFIX "operators: ")

add_executable(stilltracking-project-tests
  project/build_test.cpp
  project/create_test.cpp
  project/open_test.cpp
  project/project_file_test.cpp
  project/project_json_test.cpp
  project/running_project_test.cpp)
target_link_libraries(stilltracking-project-tests
  PRIVATE Catch2::Catch2WithMain stilltracking-project)
catch_discover_tests(stilltracking-project-tests TEST_PREFIX "project: ")
