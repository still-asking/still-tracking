# SPDX-FileCopyrightText: 2026 Still Asking SAS
# SPDX-FileContributor: Nicolas Désilles
#
# SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

add_executable(stilltracking-core src/main.cpp)
target_link_libraries(stilltracking-core PRIVATE stilltracking-log)

add_subdirectory(tests)
