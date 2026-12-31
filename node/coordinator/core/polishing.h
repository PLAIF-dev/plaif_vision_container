#pragma once

#include <cstdint>
#include <vector>

#include "capture.h"
#include "cell-route.h"
#include "seat-info.h"
#include "segmentation.h"

namespace vision {

struct PolishingRequest final {
  SeatInfo      seat;
  CaptureHandle capture_handle;
  MaskHandle    mask_handle;
};

struct PolishingResponse final {
  std::uint8_t           err_code{0};
  std::vector<CellRoute> routes;
};

} // namespace vision
