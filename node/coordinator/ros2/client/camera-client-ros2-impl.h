#pragma once

#include <cstdint>
#include <memory>
#include <plaif_vision_msgs/srv/query_payload_size.hpp>
#include <plaif_vision_msgs/srv/request_capture.hpp>
#include <rclcpp/rclcpp.hpp>

#include "client/camera-client-ros2.h"

namespace vision::ros2 {

class CameraClientRos2::Impl final {
 public:
  Impl(rclcpp::Node&                          node,
       std::shared_ptr<rclcpp::CallbackGroup> cb_group);
  ~Impl();

  auto QueryPayloadSize(const CapturePayloadSizeRequest& req,
                        std::int64_t                     timeout_ms) -> ClientResponse<CapturePayloadSizeResponse>;
  auto RequestCapture(const CaptureRequest& req) -> ClientResponse<CaptureResponse>;

 private:
  using QueryPayloadSizeSrv = plaif_vision_msgs::srv::QueryPayloadSize;
  using RequestCaptureSrv   = plaif_vision_msgs::srv::RequestCapture;

  rclcpp::Client<QueryPayloadSizeSrv>::SharedPtr size_client_;
  rclcpp::Client<RequestCaptureSrv>::SharedPtr   capture_client_;
};

} // namespace vision::ros2
