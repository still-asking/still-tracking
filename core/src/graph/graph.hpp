// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception

#pragma once

#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "graph/operator.hpp"

namespace stilltracking::graph {

struct Connection {
  std::string from;
  std::string output;
  std::string to;
  std::string input;

  bool operator==(const Connection&) const = default;
};

struct Refusal {
  std::string code;
  std::string message;
  std::string field;
};

struct Node {
  OperatorDescription description;
  // shared with the scheduler that runs it
  std::shared_ptr<Operator> instance;
};

class Graph {
 private:
  std::map<std::string, Node> nodes_;
  std::vector<Connection> connections_;

  std::set<std::string> downstream_of(const std::string& id) const;

 public:
  std::optional<Refusal> add(const std::string& id, Node node);
  std::optional<Refusal> remove(const std::string& id);
  std::optional<Refusal> connect(const Connection& connection);
  std::optional<Refusal> disconnect(const Connection& connection);

  const std::map<std::string, Node>& nodes() const {
    return nodes_;
  }
  const std::vector<Connection>& connections() const {
    return connections_;
  }
};

}  // namespace stilltracking::graph
