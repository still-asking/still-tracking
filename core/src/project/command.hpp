// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <variant>

#include "graph/message.hpp"
#include "graph/refusal.hpp"
#include "graph/setting.hpp"
#include "project/project.hpp"

namespace stilltracking::project {

struct AddOperator {
  std::string space;
  std::string type;
  std::string name;
  CanvasPosition canvas;
};

// it has no position in the space until PlaceSource gives one
struct AddSource {
  std::string space;
  std::string name;
  DeviceModel model;
  graph::DataType type = graph::DataType::detections;  // one of the streams of the model
  CanvasPosition canvas;
};

struct PlaceSource {
  std::string id;
  Pose pose;
};

// removes the link to the device, and keeps the settings that fit the new model
struct ChangeModel {
  std::string id;
  DeviceModel model;
};

// the device must be connected. replaces the link that the source already has
struct LinkDevice {
  std::string id;
  DeviceLink device;
};

struct UnlinkDevice {
  std::string id;
};

// a node is an operator or a source, like in the graph
struct RenameNode {
  std::string id;
  std::string name;
};

struct RemoveNode {
  std::string id;
};

struct MoveNode {
  std::string id;
  CanvasPosition canvas;
};

struct Connect {
  Connection connection;
};

struct Disconnect {
  Connection connection;
};

// of an operator or a source
struct ChangeSettings {
  std::string id;
  graph::Settings settings;  // only the values that change
};

struct RenameProject {
  std::string name;
};

using Change = std::variant<AddOperator, AddSource, PlaceSource, ChangeModel, LinkDevice,
                            UnlinkDevice, RenameNode, RemoveNode, MoveNode, Connect, Disconnect,
                            ChangeSettings, RenameProject>;

struct Command {
  std::uint64_t revision = 0;  // the one it was based on
  Change change;
};

struct Answer {
  std::uint64_t revision = 0;
  std::string created_id = {};
  // the change is active, but it is not in the file
  std::optional<graph::Refusal> save_problem = {};
};

}  // namespace stilltracking::project
