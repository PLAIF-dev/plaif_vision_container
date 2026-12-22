#pragma once

#include <cstdint>
#include <vector>

#include "interface/dto/capture.h"
#include "interface/dto/cell-route.h"
#include "interface/dto/seat-info.h"
#include "interface/dto/segmentation.h"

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
