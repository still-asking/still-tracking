// SPDX-FileCopyrightText: 2026 Still Asking SAS
// SPDX-FileContributor: Nicolas Désilles
//
// SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception
//

#include "operators/translate.hpp"

#include <types_generated.h>

#include <memory>

#include "catch2/catch_test_macros.hpp"
#include "graph/message.hpp"
#include "graph/operator.hpp"
#include "graph/setting.hpp"
#include "stilltracking/messages.hpp"

namespace operators = stilltracking::operators;
namespace graph = stilltracking::graph;
namespace messages = stilltracking::messages;

TEST_CASE("translate moves detections by x y z") {
  operators::Translate translate_op;
  translate_op.on_settings({{"x", 1.0}, {"y", 1.0}, {"z", 1.0}});

  // making a message
  messages::DetectionData detection =
      messages::DetectionData{.position = messages::Vec3{1.0, 0.0, 0.0},
                              .covariance = messages::Covariance{0.0, 0.0, 0.0, 0.0, 0.0, 0.0}};
  std::shared_ptr<const graph::SourceDescription> source =
      std::make_shared<const graph::SourceDescription>(
          graph::SourceDescription{.id = "test-source"});
  messages::DetectionsData data = messages::DetectionsData{
      .source = source->id, .coordinate_system = "test-cs", .detections = {detection}};
  std::shared_ptr<const graph::Message> test_message =
      std::make_shared<const graph::Message>(graph::Message{
          .time = 3,
          .data = data,
          .source = source,
      });

  // sending the message to the op
  std::vector<graph::Result> results = translate_op.on_data("detections", test_message);

  // checks
  REQUIRE(results.size() == 1);

  graph::Result result = results.front();
  CHECK(result.output == "detections");

  std::shared_ptr<const graph::Message> result_message = result.message;
  CHECK(result_message->time == 3);

  const auto& result_data = std::get<messages::DetectionsData>(result_message->data);
  REQUIRE(result_data.detections.size() == 1);

  const auto& position = result_data.detections.front().position;
  CHECK(position.x() == 2);
  CHECK(position.y() == 1);
  CHECK(position.z() == 1);
}
