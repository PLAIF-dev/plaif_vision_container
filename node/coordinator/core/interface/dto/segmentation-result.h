#pragma once

#include <cstdint>

namespace vision {

struct MaskHandle final {};

struct SegmentationResult final {
  std::uint8_t err_code{0};
  MaskHandle   mask;
};

}
