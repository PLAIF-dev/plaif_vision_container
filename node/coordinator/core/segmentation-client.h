#pragma once

#include <cstdint>

#include "client-response.h"
#include "segmentation.h"

namespace vision {

class ISegmentationClient {
 public:
  virtual ~ISegmentationClient() = default;

  [[nodiscard]] virtual auto QueryPayloadSize(const MaskPayloadSizeRequest& req,
                                              std::int64_t                  timeout_ms) -> ClientResponse<MaskPayloadSizeResponse> = 0;

  [[nodiscard]] virtual auto RequestSegmentation(const SegmentationRequest& req) -> ClientResponse<SegmentationResponse> = 0;
};

} // namespace vision
