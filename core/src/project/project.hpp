// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <stilltracking/driver_description.hpp>
#include <string>
#include <vector>

#include "graph/message.hpp"
#include "graph/setting.hpp"

// the setup as the project file describes it. nothing here runs
namespace stilltracking::project {

// where a source is in its space
struct Pose {
  std::array<double, 3> position = {0, 0, 0};     // metres
  std::array<double, 4> rotation = {0, 0, 0, 1};  // quaternion x, y, z, w
};

// the top left corner of a node in the graph editor, in pixels at 100% zoom. y goes down
struct CanvasPosition {
  double x = 0;
  double y = 0;

  bool operator==(const CanvasPosition&) const = default;
};

struct Region {
  std::string id;
  std::string name;
  std::string comment = {};
};

using driver::DeviceModel;

// the physical device that fills a source
struct DeviceLink {
  std::string program;
  std::string key;
  std::string stream;

  bool operator==(const DeviceLink&) const = default;
};

struct Source {
  std::string id;
  std::string name;
  std::string comment = {};
  graph::DataType type = graph::DataType::detections;
  CanvasPosition canvas = {};
  DeviceModel model;
  std::optional<Pose> pose = {};          // empty until someone places the source
  std::optional<DeviceLink> device = {};  // empty until a device is linked
  graph::Settings settings = {};
};

struct Operator {
  std::string id;
  std::string name;
  std::string comment = {};
  std::string type;
  CanvasPosition canvas = {};
  graph::Settings settings = {};
};

struct Connection {
  std::string from;
  std::string output = {};  // empty when the operator has only one output
  std::string to;
  std::string input = {};  // empty when the operator has only one input
  std::string comment = {};
};

// each space is a complete graph by itself
struct Space {
  std::string id;
  std::string name;
  std::string comment = {};
  std::vector<Region> regions = {};
  std::vector<Source> sources = {};
  std::vector<Operator> operators = {};
  std::vector<Connection> connections = {};
};

struct Project {
  std::uint64_t revision = 0;  // increases by one with each command
  std::string id;
  std::string name;
  std::string comment = {};
  std::vector<Space> spaces = {};
};

}  // namespace stilltracking::project
