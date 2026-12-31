// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "project/create.hpp"

#include <nanoid/nanoid.h>

#include <cstddef>

namespace stilltracking::project {

std::string create_identifier() {
  // the "no look-alikes" alphabet of nanoid-dictionary
  static const std::string alphabet = "346789ABCDEFGHJKLMNPQRTUVWXYabcdefghijkmnpqrtwxyz";
  constexpr std::size_t length = 12;
  return nanoid::generate(alphabet, length);
}

Project create_project() {
  return Project{.id = create_identifier(),
                 .name = "New project",
                 .spaces = {Space{.id = create_identifier(), .name = "Space 1"}}};
}

}  // namespace stilltracking::project
