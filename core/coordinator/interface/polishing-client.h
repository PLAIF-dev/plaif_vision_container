#pragma once

#include <cstdint>
#include <vector>

#include "coordinator/interface/camera-client.h"
#include "coordinator/interface/segmentation-client.h"
#include "coordinator/interface/vision-controller.h"

namespace vision {

struct PolishingResult final {
  std::uint8_t error_code{0};
  std::vector<CellRoute> routes;
};

class IPolishingClient {
 public:
  virtual ~IPolishingClient() = default;

  virtual auto RequestPolishing(const SeatInfo& seat,
                                const CaptureHandle& capture,
                                const MaskHandle& mask) -> PolishingResult = 0;
  virtual auto Cancel() -> void = 0;
};

}
