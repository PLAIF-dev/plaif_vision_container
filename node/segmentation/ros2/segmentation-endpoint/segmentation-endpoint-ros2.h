#pragma once

#include <memory>
#include <rclcpp/rclcpp.hpp>

namespace vision::ros2 {

class SegmentationEndpointRos2 final {
 public:
  explicit SegmentationEndpointRos2(rclcpp::Node& node);
  ~SegmentationEndpointRos2();

  SegmentationEndpointRos2(const SegmentationEndpointRos2&)                    = delete;
  auto operator=(const SegmentationEndpointRos2&) -> SegmentationEndpointRos2& = delete;
  SegmentationEndpointRos2(SegmentationEndpointRos2&&)                         = delete;
  auto operator=(SegmentationEndpointRos2&&) -> SegmentationEndpointRos2&      = delete;

 private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace vision::ros2
