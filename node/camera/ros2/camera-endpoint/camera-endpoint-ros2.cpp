#include "camera-endpoint/camera-endpoint-ros2.h"

#include <plaif_logger/logger.h>

#include <cstdint>
#include <memory>
#include <plaif_vision_msgs/srv/query_payload_size.hpp>
#include <plaif_vision_msgs/srv/request_capture.hpp>
#include <rclcpp/rclcpp.hpp>
#include <utility>

namespace vision::ros2 {

namespace {

using QueryPayloadSizeSrv = plaif_vision_msgs::srv::QueryPayloadSize;
using RequestCaptureSrv   = plaif_vision_msgs::srv::RequestCapture;

constexpr const char*   kQueryPayloadSizeService = "vision/camera/query_payload_size";
constexpr const char*   kCaptureService          = "vision/camera/capture";
constexpr std::uint64_t kCapturePayloadBytes     = 4096u;

} // namespace

struct CameraEndpointRos2Impl final {
  rclcpp::CallbackGroup::SharedPtr                cb_group_;
  rclcpp::Service<QueryPayloadSizeSrv>::SharedPtr size_service_;
  rclcpp::Service<RequestCaptureSrv>::SharedPtr   capture_service_;
};

CameraEndpointRos2::CameraEndpointRos2(rclcpp::Node& node)
    : impl_(std::make_shared<CameraEndpointRos2Impl>()) {
  impl_->cb_group_ = node.create_callback_group(rclcpp::CallbackGroupType::Reentrant);

  impl_->size_service_ = node.create_service<QueryPayloadSizeSrv>(
      kQueryPayloadSizeService,
      [](const std::shared_ptr<QueryPayloadSizeSrv::Request>&,
         const std::shared_ptr<QueryPayloadSizeSrv::Response>& resp) {
        resp->error_code = 0u;
        resp->bytes      = kCapturePayloadBytes;
        LogInfo("camera payload size 요청 수신 : bytes {}", resp->bytes);
      },
      rclcpp::ServicesQoS(),
      impl_->cb_group_);

  impl_->capture_service_ = node.create_service<RequestCaptureSrv>(
      kCaptureService,
      [](const std::shared_ptr<RequestCaptureSrv::Request>&  req,
         const std::shared_ptr<RequestCaptureSrv::Response>& resp) {
        resp->error_code = 0u;
        LogInfo("camera 촬영 요청 수신 : seat_id {}, capture_addr 0x{:x}, capture_bytes {}",
                req->seat_id,
                req->capture_handle.addr,
                req->capture_handle.bytes);
      },
      rclcpp::ServicesQoS(),
      impl_->cb_group_);

  LogInfo("camera 서비스 서버 시작 : {}, {}", kQueryPayloadSizeService, kCaptureService);
}

CameraEndpointRos2::~CameraEndpointRos2() {
  auto capture_service = std::move(impl_->capture_service_);
  auto size_service    = std::move(impl_->size_service_);
  auto cb_group        = std::move(impl_->cb_group_);
  capture_service.reset();
  size_service.reset();
  cb_group.reset();
  LogInfo("camera 서비스 서버 종료");
}

} // namespace vision::ros2
