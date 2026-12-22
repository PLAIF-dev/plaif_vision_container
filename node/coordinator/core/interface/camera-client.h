#pragma once

#include <functional>

#include "interface/dto/capture.h"
#include "interface/dto/client-response.h"

namespace vision {

class ICameraClient {
 public:
  using ResponseCallback = std::function<void(ClientResponse<CaptureResponse>)>;

  virtual ~ICameraClient() = default;

  virtual auto RequestCapture(const CaptureRequest& req,
                              ResponseCallback      on_resp) -> bool = 0;
};

} // namespace vision
