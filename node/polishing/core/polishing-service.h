#pragma once

#include "polishing-request.h"

namespace vision::polishing {

class IPolishingService {
 public:
  virtual ~IPolishingService() = default;

  [[nodiscard]] virtual auto Initialize() -> bool   = 0;
  virtual auto               Deinitialize() -> void = 0;

  [[nodiscard]] virtual auto Plan(const PolishingRequest& request) -> PolishingResponse = 0;
  virtual auto               Cancel() -> void                                           = 0;
};

} // namespace vision::polishing
