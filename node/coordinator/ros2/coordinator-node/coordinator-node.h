#pragma once

#include <memory>
#include <rclcpp/rclcpp.hpp>

#include "vision-endpoint/vision-endpoint-ros2.h"

namespace vision::ros2 {

class CoordinatorNode final : public rclcpp::Node {
 public:
  explicit CoordinatorNode(const rclcpp::NodeOptions& options);
  ~CoordinatorNode() override;

  CoordinatorNode(const CoordinatorNode&)                    = delete;
  auto operator=(const CoordinatorNode&) -> CoordinatorNode& = delete;
  CoordinatorNode(CoordinatorNode&&)                         = delete;
  auto operator=(CoordinatorNode&&) -> CoordinatorNode&      = delete;

 private:
  std::unique_ptr<VisionEndpointRos2> endpoint_;
};

} // namespace vision::ros2
