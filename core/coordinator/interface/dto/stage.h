#pragma once

#include <cstdint>

namespace vision {

enum class Stage : std::uint8_t {
  kCapture = 1,
  kSegmentation = 2,
  kPolishing = 3,
};

} // namespace vision
