# SPDX-FileCopyrightText: 2026 Still Asking SAS
# SPDX-FileContributor: Nicolas Désilles
#
# SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

find_package(spdlog CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

add_library(stilltracking-log STATIC src/log.cpp)
target_include_directories(stilltracking-log PUBLIC include)
target_link_libraries(stilltracking-log PUBLIC nlohmann_json::nlohmann_json PRIVATE spdlog::spdlog)

add_subdirectory(tests)
