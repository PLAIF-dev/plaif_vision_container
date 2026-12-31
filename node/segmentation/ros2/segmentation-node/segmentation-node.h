#pragma once

#include <rclcpp/rclcpp.hpp>

namespace vision::ros2 {

class SegmentationNode final : public rclcpp::Node {
 public:
  explicit SegmentationNode(const rclcpp::NodeOptions& options);
  ~SegmentationNode() override = default;

  SegmentationNode(const SegmentationNode&)                    = delete;
  auto operator=(const SegmentationNode&) -> SegmentationNode& = delete;
  SegmentationNode(SegmentationNode&&)                         = delete;
  auto operator=(SegmentationNode&&) -> SegmentationNode&      = delete;
};

} // namespace vision::ros2
