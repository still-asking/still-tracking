// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#include "project/to_space.hpp"

#include <Eigen/Core>
#include <Eigen/Geometry>

namespace stilltracking::project {

messages::DetectionData to_space(const messages::DetectionData& detection, const Pose& pose) {
  const auto& [x, y, z, w] = pose.rotation;
  const Eigen::Matrix3d rotation = Eigen::Quaterniond(w, x, y, z).normalized().toRotationMatrix();

  const Eigen::Vector3d position =
      rotation *
          Eigen::Vector3d(detection.position.x(), detection.position.y(), detection.position.z()) +
      Eigen::Vector3d(pose.position[0], pose.position[1], pose.position[2]);

  const auto& c = detection.covariance;
  Eigen::Matrix3d covariance;
  covariance << c.xx(), c.xy(), c.xz(), c.xy(), c.yy(), c.yz(), c.xz(), c.yz(), c.zz();
  covariance = rotation * covariance * rotation.transpose().eval();

  const Eigen::Vector3f p = position.cast<float>();
  const Eigen::Matrix3f m = covariance.cast<float>();
  return {.position = messages::Vec3{p.x(), p.y(), p.z()},
          .covariance = messages::Covariance{m(0, 0), m(0, 1), m(0, 2), m(1, 1), m(1, 2), m(2, 2)}};
}

}  // namespace stilltracking::project
