#pragma once

#include <memory>

#include "interface/polishing-client.h"

namespace rclcpp {
class CallbackGroup;
class Node;
}

namespace vision::ros2 {

class PolishingClientRos2 final : public IPolishingClient {
 public:
  PolishingClientRos2(rclcpp::Node&                          node,
                      std::shared_ptr<rclcpp::CallbackGroup> cb_group);
  ~PolishingClientRos2() override;

  auto StarttPolishing(SeatInfo           seat,
                       CaptureHandle      capture,
                       MaskHandle         mask,
                       FeedbackCallback   on_feedback,
                       CompletionCallback on_complete) -> bool override;
  auto Cancel() -> void override;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}
