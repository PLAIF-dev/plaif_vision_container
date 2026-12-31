#pragma once

#include <cstdint>
#include <functional>

#include "client-response.h"
#include "segmentation.h"

namespace vision {

class ISegmentationClient {
 public:
  using ResponseCallback = std::function<void(ClientResponse<SegmentationResponse>)>;

  virtual ~ISegmentationClient() = default;

  [[nodiscard]] virtual auto QueryPayloadSize(const MaskPayloadSizeRequest& req,
                                              std::int64_t                  timeout_ms) -> ClientResponse<MaskPayloadSizeResponse> = 0;

  virtual auto RequestSegmentation(const SegmentationRequest& req,
                                   ResponseCallback           on_resp) -> bool = 0;
};

} // namespace vision
