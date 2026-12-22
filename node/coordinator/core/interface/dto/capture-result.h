#pragma once

#include <cstdint>

namespace vision {

struct CaptureHandle final {};

struct CaptureResult final {
  std::uint8_t  err_code{0};
  CaptureHandle capture_handle;
};

}
