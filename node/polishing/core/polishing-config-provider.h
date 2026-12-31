#pragma once

#include <memory>

#include "polishing-config.h"
#include "polishing-error.h"

namespace vision::polishing {

struct ConfigLoadResult final {
  PolishingStatus                                status{};
  std::shared_ptr<const PolishingConfigSnapshot> snapshot;
};

class IPolishingConfigProvider {
 public:
  virtual ~IPolishingConfigProvider() = default;

  [[nodiscard]] virtual auto Load() -> PolishingStatus     = 0;
  [[nodiscard]] virtual auto Current() -> ConfigLoadResult = 0;
};

} // namespace vision::polishing
