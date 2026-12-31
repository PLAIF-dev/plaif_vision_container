#pragma once

#include <memory>
#include <rclcpp/rclcpp.hpp>

namespace vision::ros2 {

struct SegmentationEndpointRos2Impl;

class SegmentationEndpointRos2 final {
 public:
  explicit SegmentationEndpointRos2(rclcpp::Node& node);
  ~SegmentationEndpointRos2();

  SegmentationEndpointRos2(const SegmentationEndpointRos2&)                    = delete;
  auto operator=(const SegmentationEndpointRos2&) -> SegmentationEndpointRos2& = delete;
  SegmentationEndpointRos2(SegmentationEndpointRos2&&)                         = delete;
  auto operator=(SegmentationEndpointRos2&&) -> SegmentationEndpointRos2&      = delete;

 private:
  std::shared_ptr<SegmentationEndpointRos2Impl> impl_;
};

} // namespace vision::ros2
