#include "segmentation-node/segmentation-node.h"

#include <memory>
#include <rclcpp_components/register_node_macro.hpp>

namespace vision::ros2 {

SegmentationNode::SegmentationNode(const rclcpp::NodeOptions& options)
    : rclcpp::Node("segmentation_node",
                   options),
      endpoint_(std::make_unique<SegmentationEndpointRos2>(*this)) {}

SegmentationNode::~SegmentationNode() { endpoint_.reset(); }

} // namespace vision::ros2

RCLCPP_COMPONENTS_REGISTER_NODE(vision::ros2::SegmentationNode)
