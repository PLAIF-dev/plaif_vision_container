#include "polishing-node/polishing-node.h"

#include <rclcpp_components/register_node_macro.hpp>

namespace vision::ros2 {

PolishingNode::PolishingNode(const rclcpp::NodeOptions& options)
    : rclcpp::Node("polishing_node", options) {}

} // namespace vision::ros2

RCLCPP_COMPONENTS_REGISTER_NODE(vision::ros2::PolishingNode)
