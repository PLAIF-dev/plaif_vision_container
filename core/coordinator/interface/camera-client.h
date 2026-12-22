#pragma once

#include <cstdint>
#include <memory>

#include "coordinator/interface/vision-controller.h"

namespace vision {

struct CaptureHandle final {
  std::shared_ptr<const void> data;
};

struct CaptureResult final {
  std::uint8_t error_code{0};
  CaptureHandle capture;
};

class ICameraClient {
 public:
  virtual ~ICameraClient() = default;

  virtual auto RequestCapture(const SeatInfo& seat) -> CaptureResult = 0;
  virtual auto Cancel() -> void = 0;
};

}
