#pragma once

#include <cstdint>
#include <string>

#include "interface/dto/capture.h"

namespace vision {

struct MaskHandle final {
  std::uintptr_t addr{0};
  std::uint64_t  bytes{0};
};

struct MaskPayloadSizeRequest final {};

struct MaskPayloadSizeResponse final {
  std::uint8_t  err_code{0};
  std::uint64_t bytes{0};
};

struct SegmentationRequest final {
  std::string   seat_id;
  CaptureHandle capture_handle;
  MaskHandle    mask_handle;
};

struct SegmentationResponse final {
  std::uint8_t err_code{0};
};

} // namespace vision
