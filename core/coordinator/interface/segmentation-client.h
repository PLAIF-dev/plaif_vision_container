#pragma once

#include <cstdint>
#include <memory>

#include "coordinator/interface/camera-client.h"

namespace vision {

struct MaskHandle final {
  std::shared_ptr<const void> data;
};

struct SegmentationResult final {
  std::uint8_t error_code{0};
  MaskHandle mask;
};

class ISegmentationClient {
 public:
  virtual ~ISegmentationClient() = default;

  virtual auto RequestSegmentation(const CaptureHandle& capture) -> SegmentationResult = 0;
  virtual auto Cancel() -> void = 0;
};

}
