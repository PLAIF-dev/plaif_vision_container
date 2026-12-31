#pragma once

#include <memory>
#include <rclcpp/rclcpp.hpp>

namespace vision::ros2 {

struct CameraEndpointRos2Impl;

class CameraEndpointRos2 final {
 public:
  explicit CameraEndpointRos2(rclcpp::Node& node);
  ~CameraEndpointRos2();

  CameraEndpointRos2(const CameraEndpointRos2&)                    = delete;
  auto operator=(const CameraEndpointRos2&) -> CameraEndpointRos2& = delete;
  CameraEndpointRos2(CameraEndpointRos2&&)                         = delete;
  auto operator=(CameraEndpointRos2&&) -> CameraEndpointRos2&      = delete;

 private:
  std::shared_ptr<CameraEndpointRos2Impl> impl_;
};

} // namespace vision::ros2
