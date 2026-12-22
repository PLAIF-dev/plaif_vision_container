#pragma once

#include <cstdint>

#include "coordinator/interface/dto/capture-handle.h"

namespace vision {

struct CaptureResult final {
  std::uint8_t err_code{0};
  CaptureHandle capture_handle;
};

} // namespace vision
