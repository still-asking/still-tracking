# SPDX-FileCopyrightText: 2026 Still Asking SAS
# SPDX-FileContributor: Nicolas Désilles
#
# SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

# what the core and the drivers say to each other
add_library(stilltracking-driver STATIC src/driver_description.cpp src/driver_messages.cpp)
target_include_directories(stilltracking-driver PUBLIC include)
target_link_libraries(stilltracking-driver PUBLIC stilltracking-common stilltracking-log)

add_subdirectory(tests)
