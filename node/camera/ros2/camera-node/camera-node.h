#pragma once

#include <rclcpp/rclcpp.hpp>

namespace vision::ros2 {

class CameraNode final : public rclcpp::Node {
 public:
  explicit CameraNode(const rclcpp::NodeOptions& options);
  ~CameraNode() override = default;

  CameraNode(const CameraNode&)                    = delete;
  auto operator=(const CameraNode&) -> CameraNode& = delete;
  CameraNode(CameraNode&&)                         = delete;
  auto operator=(CameraNode&&) -> CameraNode&      = delete;
};

} // namespace vision::ros2
