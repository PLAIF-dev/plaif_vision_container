#pragma once

#include <memory>
#include <rclcpp/rclcpp.hpp>

namespace vision::ros2 {

class CameraEndpointRos2 final {
 public:
  explicit CameraEndpointRos2(rclcpp::Node& node);
  ~CameraEndpointRos2();

  CameraEndpointRos2(const CameraEndpointRos2&)                    = delete;
  auto operator=(const CameraEndpointRos2&) -> CameraEndpointRos2& = delete;
  CameraEndpointRos2(CameraEndpointRos2&&)                         = delete;
  auto operator=(CameraEndpointRos2&&) -> CameraEndpointRos2&      = delete;

 private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace vision::ros2
