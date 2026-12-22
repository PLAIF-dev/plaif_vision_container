#pragma once

#include <cstdint>

#include "coordinator/interface/dto/mask-handle.h"

namespace vision {

struct SegmentationResult final {
  std::uint8_t err_code{0};
  MaskHandle mask;
};

} // namespace vision
