#pragma once

#include <memory>

#include "controller-asset.h"
#include "polishing-error.h"

namespace vision::polishing {

struct ControllerAssetLoadResult final {
  PolishingStatus                                status{};
  std::shared_ptr<const ControllerAssetSnapshot> snapshot;
};

class IControllerAssetProvider {
 public:
  virtual ~IControllerAssetProvider() = default;

  [[nodiscard]] virtual auto Load() -> PolishingStatus              = 0;
  [[nodiscard]] virtual auto Current() -> ControllerAssetLoadResult = 0;
};

} // namespace vision::polishing
