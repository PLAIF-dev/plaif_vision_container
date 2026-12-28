#pragma once

#include <memory>
#include <rclcpp/rclcpp.hpp>
#include <string>

#include "interface/vision-controller.h"
#include "interface/vision-endpoint.h"

namespace vision::ros2 {

class VisionEndpointRos2 final : public IVisionEndpoint {
 public:
  VisionEndpointRos2(rclcpp::Node&                      node,
                     std::string                        cfg_dir,
                     std::unique_ptr<IVisionController> ctrl);
  ~VisionEndpointRos2() override;

  VisionEndpointRos2(const VisionEndpointRos2&) = delete;
  auto operator=(const VisionEndpointRos2&) -> VisionEndpointRos2& = delete;
  VisionEndpointRos2(VisionEndpointRos2&&) = delete;
  auto operator=(VisionEndpointRos2&&) -> VisionEndpointRos2& = delete;

  [[nodiscard]] auto Start() -> bool override;
  auto               Stop() -> void override;

 private:
  struct Impl;
  std::unique_ptr<Impl>              impl_;
  std::unique_ptr<IVisionController> ctrl_;
};

} // namespace vision::ros2
