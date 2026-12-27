#pragma once

#include <cstdint>
#include <functional>

#include "interface/dto/capture.h"
#include "interface/dto/client-response.h"

namespace vision {

class ICameraClient {
 public:
  using ResponseCallback = std::function<void(ClientResponse<CaptureResponse>)>;

  virtual ~ICameraClient() = default;

  [[nodiscard]] virtual auto QueryPayloadSize(const CapturePayloadSizeRequest& req,
                                              std::int64_t                     timeout_ms) -> ClientResponse<CapturePayloadSizeResponse> = 0;

  virtual auto RequestCapture(const CaptureRequest& req,
                              ResponseCallback      on_resp) -> bool = 0;
};

} // namespace vision
