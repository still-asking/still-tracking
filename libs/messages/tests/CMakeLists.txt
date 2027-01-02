# SPDX-FileCopyrightText: 2026 Still Asking SAS
# SPDX-FileContributor: Nicolas Désilles
#
# SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

find_package(Catch2 3 CONFIG REQUIRED)

include(Catch)

add_executable(stilltracking-messages-tests messages_test.cpp)
target_link_libraries(stilltracking-messages-tests PRIVATE Catch2::Catch2WithMain)
target_link_libraries(stilltracking-messages-tests PRIVATE stilltracking-messages)

catch_discover_tests(stilltracking-messages-tests TEST_PREFIX "messages: ")
