#pragma once

#include <memory>

#include "interface/segmentation-client.h"

namespace rclcpp {
class CallbackGroup;
class Node;
}

namespace vision::ros2 {

class SegmentationClientRos2 final : public ISegmentationClient {
 public:
  SegmentationClientRos2(rclcpp::Node&                          node,
                         std::shared_ptr<rclcpp::CallbackGroup> cb_group);
  ~SegmentationClientRos2() override;

  auto StartSegmentation(CaptureHandle      capture,
                         FeedbackCallback   on_feedback,
                         CompletionCallback on_complete) -> bool override;
  auto Cancel() -> void override;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}
