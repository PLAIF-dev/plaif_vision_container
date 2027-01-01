#pragma once

#include <cstdint>
#include <optional>

#include "frame-manager.h"

namespace vision {

class IFrameStorage {
 public:
  virtual ~IFrameStorage() = default;

  [[nodiscard]] virtual auto Allocate(std::uint64_t capture_bytes,
                                      std::uint64_t mask_bytes) -> std::optional<Frame> = 0;
  virtual auto               Deallocate() -> void                                       = 0;
};

} // namespace vision
