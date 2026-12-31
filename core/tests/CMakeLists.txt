# SPDX-FileCopyrightText: 2026 Still Asking SAS
# SPDX-FileContributor: Nicolas Désilles
#
# SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

find_package(Catch2 3 CONFIG REQUIRED)

include(Catch)

add_executable(stilltracking-core-tests
  graph/graph_test.cpp
  graph/inbox_test.cpp
  graph/live_scheduler_test.cpp
  graph/replay_scheduler_test.cpp
  graph/setting_test.cpp
  operators/registry_test.cpp
  operators/translate_test.cpp
  project/build_test.cpp
  project/create_test.cpp
  project/open_test.cpp
  project/project_file_test.cpp
  project/project_json_test.cpp
  project/running_project_test.cpp)
target_link_libraries(stilltracking-core-tests
  PRIVATE Catch2::Catch2WithMain stilltracking-project)
catch_discover_tests(stilltracking-core-tests)
