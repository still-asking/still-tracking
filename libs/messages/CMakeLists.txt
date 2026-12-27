# SPDX-FileCopyrightText: 2026 Still Asking SAS
# SPDX-FileContributor: Nicolas Désilles
#
# SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

find_package(flatbuffers CONFIG REQUIRED)

set(schemas
  ${PROJECT_SOURCE_DIR}/schemas/streams/types.fbs
  ${PROJECT_SOURCE_DIR}/schemas/streams/detections.fbs
  ${PROJECT_SOURCE_DIR}/schemas/streams/targets.fbs)

set(generated_folder ${CMAKE_CURRENT_BINARY_DIR}/generated)

set(generated_headers
  ${generated_folder}/types_generated.h
  ${generated_folder}/detections_generated.h
  ${generated_folder}/targets_generated.h)

# Generate the C++ headers again whenever a definition changes
add_custom_command(
  OUTPUT ${generated_headers}
  COMMAND flatbuffers::flatc --cpp -o ${generated_folder} ${schemas}
  DEPENDS ${schemas}
  VERBATIM)

add_library(stilltracking-messages STATIC src/messages.cpp ${generated_headers})
target_include_directories(stilltracking-messages PUBLIC include)
# SYSTEM: generated code is not ours, so our warnings do not apply to it
target_include_directories(stilltracking-messages SYSTEM PUBLIC ${generated_folder})
target_link_libraries(stilltracking-messages PUBLIC flatbuffers::flatbuffers)

add_subdirectory(tests)
