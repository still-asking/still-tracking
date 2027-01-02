# SPDX-FileCopyrightText: 2026 Still Asking SAS
# SPDX-FileContributor: Nicolas Désilles
#
# SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

find_package(nlohmann_json CONFIG REQUIRED)

# what the core and the drivers both use
add_library(stilltracking-common STATIC
  src/config_file.cpp
  src/json_reader.cpp
  src/setting.cpp)
target_include_directories(stilltracking-common PUBLIC include)
target_link_libraries(stilltracking-common PUBLIC nlohmann_json::nlohmann_json)

add_subdirectory(tests)
