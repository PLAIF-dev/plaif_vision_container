#pragma once

#include <rclcpp/rclcpp.hpp>

namespace vision::ros2 {

class PolishingNode final : public rclcpp::Node {
 public:
  explicit PolishingNode(const rclcpp::NodeOptions& options);
  ~PolishingNode() override = default;

  PolishingNode(const PolishingNode&)                    = delete;
  auto operator=(const PolishingNode&) -> PolishingNode& = delete;
  PolishingNode(PolishingNode&&)                         = delete;
  auto operator=(PolishingNode&&) -> PolishingNode&      = delete;
};

} // namespace vision::ros2
