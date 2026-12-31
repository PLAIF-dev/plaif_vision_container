#pragma once

#include <memory>
#include <rclcpp/rclcpp.hpp>

namespace vision::ros2 {

struct PolishingEndpointRos2Impl;

class PolishingEndpointRos2 final {
 public:
  explicit PolishingEndpointRos2(rclcpp::Node& node);
  ~PolishingEndpointRos2();

  PolishingEndpointRos2(const PolishingEndpointRos2&)                    = delete;
  auto operator=(const PolishingEndpointRos2&) -> PolishingEndpointRos2& = delete;
  PolishingEndpointRos2(PolishingEndpointRos2&&)                         = delete;
  auto operator=(PolishingEndpointRos2&&) -> PolishingEndpointRos2&      = delete;

 private:
  std::shared_ptr<PolishingEndpointRos2Impl> impl_;
};

} // namespace vision::ros2
