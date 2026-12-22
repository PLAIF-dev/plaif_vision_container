#pragma once

#include <memory>

#include "interface/camera-client.h"

namespace rclcpp {
class CallbackGroup;
class Node;
}

namespace vision::ros2 {

class CameraClientRos2 final : public ICameraClient {
 public:
  CameraClientRos2(rclcpp::Node&                          node,
                   std::shared_ptr<rclcpp::CallbackGroup> cb_group);
  ~CameraClientRos2() override;

  auto StartCapture(FeedbackCallback   on_feedback,
                    CompletionCallback on_complete) -> bool override;
  auto Cancel() -> void override;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}
