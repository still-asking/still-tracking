# SPDX-FileCopyrightText: 2026 Still Asking SAS
# SPDX-FileContributor: Nicolas Désilles
#
# SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

cmake_minimum_required(VERSION 3.25)
project(StillTracking VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

enable_testing()

# Turn on compiler warnings, stop the build on warnings
add_compile_options(-Wall -Wextra -Wpedantic -Werror)

add_subdirectory(libs/common)
add_subdirectory(libs/log)
add_subdirectory(libs/messages)
add_subdirectory(libs/driver)
add_subdirectory(core)
add_subdirectory(drivers/sim)
