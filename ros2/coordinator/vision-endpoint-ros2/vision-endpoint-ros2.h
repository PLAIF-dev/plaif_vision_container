#pragma once

#include <memory>

#include "coordinator/interface/vision-controller.h"
#include "coordinator/interface/vision-endpoint.h"

namespace vision::ros2 {

class VisionEndpointRos2 final : public IVisionEndpoint {
 public:
  explicit VisionEndpointRos2(std::shared_ptr<IVisionController> controller);
  ~VisionEndpointRos2() override;

  VisionEndpointRos2(const VisionEndpointRos2&) = delete;
  auto operator=(const VisionEndpointRos2&) -> VisionEndpointRos2& = delete;
  VisionEndpointRos2(VisionEndpointRos2&&) = delete;
  auto operator=(VisionEndpointRos2&&) -> VisionEndpointRos2& = delete;

  auto Start() -> bool override;
  auto Stop() -> void override;

 private:
  std::shared_ptr<IVisionController> controller_;
};

}
