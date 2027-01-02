# SPDX-FileCopyrightText: 2026 Still Asking SAS
# SPDX-FileContributor: Nicolas Désilles
#
# SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

add_executable(stilltracking-driver-sim src/main.cpp)
target_link_libraries(stilltracking-driver-sim PRIVATE stilltracking-driver-sim-library)

find_package(httplib CONFIG REQUIRED)

add_library(stilltracking-driver-sim-library STATIC
  src/config.cpp
  src/connection.cpp
  src/moving_target.cpp
  src/simulated_device.cpp)
target_include_directories(stilltracking-driver-sim-library PUBLIC src)
target_link_libraries(stilltracking-driver-sim-library
  PUBLIC stilltracking-common stilltracking-driver stilltracking-messages
  PRIVATE stilltracking-log httplib::httplib)

add_subdirectory(tests)
