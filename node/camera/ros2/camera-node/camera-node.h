#pragma once

#include <memory>
#include <rclcpp/rclcpp.hpp>

#include "camera-endpoint/camera-endpoint-ros2.h"

namespace vision::ros2 {

class CameraNode final : public rclcpp::Node {
 public:
  explicit CameraNode(const rclcpp::NodeOptions& options);
  ~CameraNode() override;

  CameraNode(const CameraNode&)                    = delete;
  auto operator=(const CameraNode&) -> CameraNode& = delete;
  CameraNode(CameraNode&&)                         = delete;
  auto operator=(CameraNode&&) -> CameraNode&      = delete;

 private:
  std::unique_ptr<CameraEndpointRos2> endpoint_;
};

} // namespace vision::ros2
