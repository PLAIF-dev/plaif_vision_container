#pragma once

#include <cstdint>
#include <optional>

#include "capture.h"
#include "segmentation.h"

namespace vision {

struct Frame final {
  CaptureHandle capture;
  MaskHandle    mask;
};

class IFrameManager {
 public:
  virtual ~IFrameManager() = default;

  [[nodiscard]] virtual auto Initialize(std::uint64_t capture_bytes,
                                        std::uint64_t mask_bytes) -> bool = 0;
  virtual auto               Deinitialize() -> void                       = 0;
  [[nodiscard]] virtual auto Acquire() -> std::optional<Frame>            = 0;
  virtual auto               Release() -> void                            = 0;
};

} // namespace vision
