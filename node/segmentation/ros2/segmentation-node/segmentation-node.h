#pragma once

#include <memory>
#include <rclcpp/rclcpp.hpp>

#include "segmentation-endpoint/segmentation-endpoint-ros2.h"

namespace vision::ros2 {

class SegmentationNode final : public rclcpp::Node {
 public:
  explicit SegmentationNode(const rclcpp::NodeOptions& options);
  ~SegmentationNode() override;

  SegmentationNode(const SegmentationNode&)                    = delete;
  auto operator=(const SegmentationNode&) -> SegmentationNode& = delete;
  SegmentationNode(SegmentationNode&&)                         = delete;
  auto operator=(SegmentationNode&&) -> SegmentationNode&      = delete;

 private:
  std::unique_ptr<SegmentationEndpointRos2> endpoint_;
};

} // namespace vision::ros2
