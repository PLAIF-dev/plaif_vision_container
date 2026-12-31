#pragma once

#include "client-response.h"
#include "polishing.h"

namespace vision {

class IPolishingClient {
 public:
  virtual ~IPolishingClient() = default;

  [[nodiscard]] virtual auto RequestPolishing(const PolishingRequest& req) -> ClientResponse<PolishingResponse> = 0;
};

} // namespace vision
