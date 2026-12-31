#pragma once

#include <cstdint>

#include "capture.h"
#include "client-response.h"

namespace vision {

class ICameraClient {
 public:
  virtual ~ICameraClient() = default;

  [[nodiscard]] virtual auto QueryPayloadSize(const CapturePayloadSizeRequest& req,
                                              std::int64_t                     timeout_ms) -> ClientResponse<CapturePayloadSizeResponse> = 0;

  [[nodiscard]] virtual auto RequestCapture(const CaptureRequest& req) -> ClientResponse<CaptureResponse> = 0;
};

} // namespace vision
