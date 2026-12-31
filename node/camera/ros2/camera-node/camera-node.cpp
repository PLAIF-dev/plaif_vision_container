#include "camera-node/camera-node.h"

#include <rclcpp_components/register_node_macro.hpp>

namespace vision::ros2 {

CameraNode::CameraNode(const rclcpp::NodeOptions& options)
    : rclcpp::Node("camera_node", options) {}

} // namespace vision::ros2

RCLCPP_COMPONENTS_REGISTER_NODE(vision::ros2::CameraNode)
