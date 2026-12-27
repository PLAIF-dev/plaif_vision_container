#pragma once

#include <optional>

#include "interface/dto/capture.h"
#include "interface/dto/segmentation.h"

namespace vision {

struct Frame final {
  CaptureHandle capture;
  MaskHandle    mask;
};

class IFrameManager {
 public:
  virtual ~IFrameManager() = default;

  [[nodiscard]] virtual auto Acquire() -> std::optional<Frame> = 0;
  virtual auto               Release() -> void = 0;
};

} // namespace vision
