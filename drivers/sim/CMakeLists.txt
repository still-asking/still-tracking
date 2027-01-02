# SPDX-FileCopyrightText: 2026 Still Asking SAS
# SPDX-FileContributor: Nicolas Désilles
#
# SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

add_library(stilltracking-driver-sim-library STATIC src/moving_target.cpp)
target_include_directories(stilltracking-driver-sim-library PUBLIC src)
target_link_libraries(stilltracking-driver-sim-library PUBLIC stilltracking-messages)

add_subdirectory(tests)
