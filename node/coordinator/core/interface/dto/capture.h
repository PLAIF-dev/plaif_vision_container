#pragma once

#include <cstdint>
#include <string>

namespace vision {

struct CaptureHandle final {};

struct CaptureRequest final {
  std::string seat_id;
};

struct CaptureResponse final {
  std::uint8_t  err_code{0};
  CaptureHandle capture_handle;
};

} // namespace vision
