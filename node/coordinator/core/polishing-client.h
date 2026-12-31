#pragma once

#include <functional>

#include "client-response.h"
#include "polishing.h"

namespace vision {

class IPolishingClient {
 public:
  using ResponseCallback = std::function<void(ClientResponse<PolishingResponse>)>;

  virtual ~IPolishingClient() = default;

  virtual auto RequestPolishing(const PolishingRequest& req,
                                ResponseCallback        on_resp) -> bool = 0;
};

} // namespace vision
