// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <map>
#include <mutex>
#include <string>
#include <variant>

#include "graph/live_scheduler.hpp"
#include "graph/operator.hpp"
#include "graph/refusal.hpp"
#include "project/build.hpp"
#include "project/command.hpp"
#include "project/project.hpp"

namespace stilltracking::project {

class RunningProject {
 private:
  struct FoundOperator {
    Space* space = nullptr;
    Operator* op = nullptr;
  };

  // the identifier of what was created, empty if nothing was
  using Applied = std::variant<std::string, graph::Refusal>;

  mutable std::mutex mutex_;
  Project project_;
  // one per space. this list never changes, so it is read without the mutex
  std::map<std::string, graph::LiveScheduler> schedulers_;

  std::variant<FoundOperator, graph::Refusal> find_operator(const std::string& id,
                                                            const std::string& field);
  CanvasPosition* find_canvas(const std::string& id);

  // each one changes the running graph first, because it can refuse, and then the project
  Applied apply(const AddOperator& change);
  Applied apply(const RenameOperator& change);
  Applied apply(const RemoveOperator& change);
  Applied apply(const Connect& change);
  Applied apply(const Disconnect& change);
  Applied apply(const ChangeSettings& change);
  Applied apply(const RenameProject& change);
  Applied apply(const MoveBox& change);

 public:
  // the graphs are the ones built from this project
  RunningProject(Project project, Graphs graphs);

  std::variant<Answer, graph::Refusal> execute(const Command& command);
  Project project() const;
  void send(const std::string& source, const graph::Result& result, const std::string& space);
};

}  // namespace stilltracking::project
