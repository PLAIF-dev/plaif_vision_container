#pragma once

#include <cstdint>
#include <memory>

#include "segmentation-client.h"

namespace rclcpp {
class CallbackGroup;
class Node;
} // namespace rclcpp

namespace vision::ros2 {

struct SegmentationClientRos2Impl;

class SegmentationClientRos2 final : public ISegmentationClient {
 public:
  SegmentationClientRos2(rclcpp::Node&                          node,
                         std::shared_ptr<rclcpp::CallbackGroup> cb_group);
  ~SegmentationClientRos2() override;

  SegmentationClientRos2(const SegmentationClientRos2&)                    = delete;
  auto operator=(const SegmentationClientRos2&) -> SegmentationClientRos2& = delete;
  SegmentationClientRos2(SegmentationClientRos2&&)                         = delete;
  auto operator=(SegmentationClientRos2&&) -> SegmentationClientRos2&      = delete;

  [[nodiscard]] auto QueryPayloadSize(const MaskPayloadSizeRequest& req,
                                      std::int64_t                  timeout_ms) -> ClientResponse<MaskPayloadSizeResponse> override;

  [[nodiscard]] auto RequestSegmentation(const SegmentationRequest& req) -> ClientResponse<SegmentationResponse> override;

 private:
  std::shared_ptr<SegmentationClientRos2Impl> impl_;
};

} // namespace vision::ros2
