# SPDX-FileCopyrightText: 2026 Still Asking SAS
# SPDX-FileContributor: Nicolas Désilles
#
# SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

find_package(Catch2 3 CONFIG REQUIRED)

include(Catch)

add_executable(stilltracking-driver-tests driver_description_test.cpp driver_messages_test.cpp)
target_link_libraries(stilltracking-driver-tests PRIVATE Catch2::Catch2WithMain stilltracking-driver)
# one test reads the real description files
target_compile_definitions(stilltracking-driver-tests
  PRIVATE DRIVERS_FOLDER="${PROJECT_SOURCE_DIR}/drivers")
catch_discover_tests(stilltracking-driver-tests TEST_PREFIX "driver: ")
