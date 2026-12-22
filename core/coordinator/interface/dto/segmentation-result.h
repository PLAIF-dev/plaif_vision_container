#pragma once

#include <cstdint>

namespace vision {

struct MaskHandle final {
  // yet stub...
};

struct SegmentationResult final {
  std::uint8_t err_code{0};
  MaskHandle mask;
};

} // namespace vision
