#pragma once

#include <cstdint>
#include <memory>
#include <plaif_vision_msgs/srv/query_payload_size.hpp>
#include <plaif_vision_msgs/srv/request_segmentation.hpp>
#include <rclcpp/rclcpp.hpp>

#include "client/segmentation-client-ros2.h"

namespace vision::ros2 {

class SegmentationClientRos2::Impl final {
 public:
  Impl(rclcpp::Node&                          node,
       std::shared_ptr<rclcpp::CallbackGroup> cb_group);
  ~Impl();

  auto QueryPayloadSize(const MaskPayloadSizeRequest& req,
                        std::int64_t                  timeout_ms) -> ClientResponse<MaskPayloadSizeResponse>;
  auto RequestSegmentation(const SegmentationRequest& req) -> ClientResponse<SegmentationResponse>;

 private:
  using QueryPayloadSizeSrv    = plaif_vision_msgs::srv::QueryPayloadSize;
  using RequestSegmentationSrv = plaif_vision_msgs::srv::RequestSegmentation;

  rclcpp::Client<QueryPayloadSizeSrv>::SharedPtr    size_client_;
  rclcpp::Client<RequestSegmentationSrv>::SharedPtr segment_client_;
};

} // namespace vision::ros2
