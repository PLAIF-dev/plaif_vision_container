#pragma once

#include <cstdint>
#include <memory>

#include "camera-client.h"

namespace rclcpp {
class CallbackGroup;
class Node;
} // namespace rclcpp

namespace vision::ros2 {

class CameraClientRos2 final : public ICameraClient {
 public:
  CameraClientRos2(rclcpp::Node&                          node,
                   std::shared_ptr<rclcpp::CallbackGroup> cb_group);
  ~CameraClientRos2() override;

  CameraClientRos2(const CameraClientRos2&)                    = delete;
  auto operator=(const CameraClientRos2&) -> CameraClientRos2& = delete;
  CameraClientRos2(CameraClientRos2&&)                         = delete;
  auto operator=(CameraClientRos2&&) -> CameraClientRos2&      = delete;

  [[nodiscard]] auto QueryPayloadSize(const CapturePayloadSizeRequest& req,
                                      std::int64_t                     timeout_ms) -> ClientResponse<CapturePayloadSizeResponse> override;

  auto RequestCapture(const CaptureRequest& req,
                      ResponseCallback      on_resp) -> bool override;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace vision::ros2
