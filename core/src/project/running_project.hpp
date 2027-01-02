// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <stilltracking/driver_messages.hpp>
#include <stilltracking/log.hpp>
#include <string>
#include <variant>
#include <vector>

#include "devices/connected_devices.hpp"
#include "graph/live_scheduler.hpp"
#include "graph/operator.hpp"
#include "graph/refusal.hpp"
#include "graph/setting.hpp"
#include "project/command.hpp"
#include "project/open.hpp"
#include "project/project.hpp"
#include "project/source.hpp"

namespace stilltracking::project {

// the first one that is true, in this order
enum class SourceState {
  no_device,   // not linked
  offline,     // the driver is not connected, or it says that its device is not
  not_placed,  // the data arrives, but it does not enter the graph
  online,
};

class RunningProject {
 private:
  struct FoundOperator {
    Space* space = nullptr;
    Operator* op = nullptr;
  };

  struct FoundNode {
    Space* space = nullptr;
    std::variant<Operator*, Source*> node;
  };

  struct Applied {
    std::string created_id = {};
    logging::Extras log = {};  // what changed, with its previous value
  };
  using ApplyResult = std::variant<Applied, graph::Refusal>;

  mutable std::mutex mutex_;
  std::filesystem::path path_;
  std::optional<graph::Refusal> problem_;
  std::function<void(const Project&)> on_change_;
  Drivers drivers_;
  devices::ConnectedDevices& connected_devices_;
  Project project_;
  // one per space. this list never changes, so it is read without the mutex
  std::map<std::string, graph::LiveScheduler> schedulers_;

  struct LinkedSource {
    std::string id;
    std::string space;
    Pose pose;
  };
  // by stream number. it has its own mutex, so that saving the project never delays a detection
  std::mutex linked_sources_mutex_;
  std::map<std::uint32_t, LinkedSource> linked_sources_;

  std::variant<FoundOperator, graph::Refusal> find_operator(const std::string& id,
                                                            const std::string& field);
  std::variant<FoundNode, graph::Refusal> find_node(const std::string& id);
  std::variant<Source*, graph::Refusal> find_source(const std::string& id);
  std::vector<graph::SettingDescription> settings_of(const Operator& op) const;
  std::vector<graph::SettingDescription> settings_of(const Source& source) const;
  void send_all_settings(const Source& source);
  void update_linked_sources();

  // each one changes the running graph first, because it can refuse, and then the project
  ApplyResult apply(const AddOperator& change);
  ApplyResult apply(const AddSource& change);
  ApplyResult apply(const PlaceSource& change);
  ApplyResult apply(const ChangeModel& change);
  ApplyResult apply(const LinkDevice& change);
  ApplyResult apply(const UnlinkDevice& change);
  ApplyResult apply(const RenameNode& change);
  ApplyResult apply(const RemoveNode& change);
  ApplyResult apply(const MoveNode& change);
  ApplyResult apply(const Connect& change);
  ApplyResult apply(const Disconnect& change);
  ApplyResult apply(const ChangeSettings& change);
  ApplyResult apply(const RenameProject& change);

 public:
  // connected_devices must live longer than this object.
  // on_change receives each new revision, in order. it must not call this object
  RunningProject(OpenedProject opened, devices::ConnectedDevices& connected_devices,
                 std::function<void(const Project&)> on_change = {});

  // session is who sends the command
  std::variant<Answer, graph::Refusal> execute(const Command& command, const std::string& session);
  Project project() const;
  // by source. never saved, because it depends on the devices
  std::map<std::string, SourceState> source_states() const;
  // sends their settings to the linked devices of this driver, and then accepts their data
  void on_driver_connected(const driver::ConnectRequest& driver);
  // a binary message of a driver. it is ignored when its stream feeds no source that is placed
  std::optional<graph::Refusal> on_driver_data(std::span<const std::uint8_t> message);
  void send(const std::string& source, const graph::Result& result, const std::string& space);
};

}  // namespace stilltracking::project
