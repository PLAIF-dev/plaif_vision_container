#pragma once

#include <cstdint>
#include <string>

namespace vision {

struct CaptureHandle final {
  std::uintptr_t addr{0};
  std::uint64_t  bytes{0};
};

struct CapturePayloadSizeRequest final {};

struct CapturePayloadSizeResponse final {
  std::uint8_t  err_code{0};
  std::uint64_t bytes{0};
};

struct CaptureRequest final {
  std::string   seat_id;
  CaptureHandle capture_handle;
};

struct CaptureResponse final {
  std::uint8_t err_code{0};
};

} // namespace vision
