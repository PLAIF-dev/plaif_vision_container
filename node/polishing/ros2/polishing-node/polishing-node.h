#pragma once

#include <memory>
#include <rclcpp/rclcpp.hpp>

#include "polishing-endpoint/polishing-endpoint-ros2.h"

namespace vision::ros2 {

class PolishingNode final : public rclcpp::Node {
 public:
  explicit PolishingNode(const rclcpp::NodeOptions& options);
  ~PolishingNode() override;

  PolishingNode(const PolishingNode&)                    = delete;
  auto operator=(const PolishingNode&) -> PolishingNode& = delete;
  PolishingNode(PolishingNode&&)                         = delete;
  auto operator=(PolishingNode&&) -> PolishingNode&      = delete;

 private:
  std::unique_ptr<PolishingEndpointRos2> endpoint_;
};

} // namespace vision::ros2
