#pragma once

#include <memory>
#include <rclcpp/rclcpp.hpp>
#include <string>

#include "vision-controller.h"
#include "vision-endpoint.h"

namespace vision::ros2 {

struct VisionEndpointRos2Impl;

class VisionEndpointRos2 final : public IVisionEndpoint {
 public:
  VisionEndpointRos2(rclcpp::Node&                      node,
                     std::string                        cfg_dir,
                     std::unique_ptr<IVisionController> ctrl);
  ~VisionEndpointRos2() override;

  VisionEndpointRos2(const VisionEndpointRos2&)                    = delete;
  auto operator=(const VisionEndpointRos2&) -> VisionEndpointRos2& = delete;
  VisionEndpointRos2(VisionEndpointRos2&&)                         = delete;
  auto operator=(VisionEndpointRos2&&) -> VisionEndpointRos2&      = delete;

  [[nodiscard]] auto Start() -> bool override;
  auto               Stop() -> void override;

 private:
  std::shared_ptr<VisionEndpointRos2Impl> impl_;
};

} // namespace vision::ros2
