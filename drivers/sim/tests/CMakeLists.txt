# SPDX-FileCopyrightText: 2026 Still Asking SAS
# SPDX-FileContributor: Nicolas Désilles
#
# SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

find_package(Catch2 3 CONFIG REQUIRED)

include(Catch)

add_executable(stilltracking-driver-sim-tests moving_target_test.cpp)
target_link_libraries(stilltracking-driver-sim-tests PRIVATE Catch2::Catch2WithMain stilltracking-driver-sim-library)
catch_discover_tests(stilltracking-driver-sim-tests TEST_PREFIX "driver-sim: ")
