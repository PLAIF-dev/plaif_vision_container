#pragma once

#include <memory>
#include <rclcpp/rclcpp.hpp>

#include "vision-controller.h"
#include "vision-endpoint/vision-endpoint-ros2.h"

namespace vision::ros2 {

class CoordinatorNode final : public rclcpp::Node {
 public:
  explicit CoordinatorNode(const rclcpp::NodeOptions& options);
  CoordinatorNode(const rclcpp::NodeOptions&         options,
                  std::unique_ptr<IVisionController> ctrl);
  ~CoordinatorNode() override;

  CoordinatorNode(const CoordinatorNode&)                    = delete;
  auto operator=(const CoordinatorNode&) -> CoordinatorNode& = delete;
  CoordinatorNode(CoordinatorNode&&)                         = delete;
  auto operator=(CoordinatorNode&&) -> CoordinatorNode&      = delete;

 private:
  auto ShutdownPlaifLogger() -> void;

  std::unique_ptr<VisionEndpointRos2> endpoint_;
};

} // namespace vision::ros2
