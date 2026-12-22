#pragma once

#include <cstdint>
#include <string>

#include "interface/dto/capture.h"

namespace vision {

struct MaskHandle final {};

struct SegmentationRequest final {
  std::string   seat_id;
  CaptureHandle capture_handle;
};

struct SegmentationResponse final {
  std::uint8_t err_code{0};
  MaskHandle   mask_handle;
};

} // namespace vision
