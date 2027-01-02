#include "client/camera-client-ros2.h"

#include <plaif_logger/logger.h>

#include <chrono>
#include <cstdint>
#include <future>
#include <memory>
#include <optional>
#include <plaif_vision_msgs/srv/query_payload_size.hpp>
#include <plaif_vision_msgs/srv/request_capture.hpp>
#include <rclcpp/rclcpp.hpp>
#include <string>
#include <utility>

#include "client/camera-client-ros2-impl.h"

namespace vision::ros2 {

namespace {

constexpr const char*  kQueryPayloadSizeService = "vision/camera/query_payload_size";
constexpr const char*  kCaptureService          = "vision/camera/capture";
constexpr std::int64_t kRequestTimeoutMs        = 30000;

} // namespace

CameraClientRos2::Impl::Impl(rclcpp::Node&                          node,
                             std::shared_ptr<rclcpp::CallbackGroup> cb_group)
    : size_client_(node.create_client<QueryPayloadSizeSrv>(kQueryPayloadSizeService,
                                                           rclcpp::ServicesQoS(),
                                                           cb_group)),
      capture_client_(node.create_client<RequestCaptureSrv>(kCaptureService,
                                                            rclcpp::ServicesQoS(),
                                                            cb_group)) {}

CameraClientRos2::Impl::~Impl() {
  capture_client_.reset();
  size_client_.reset();
}

auto CameraClientRos2::Impl::QueryPayloadSize(const CapturePayloadSizeRequest&,
                                              std::int64_t timeout_ms) -> ClientResponse<CapturePayloadSizeResponse> {
  if (!size_client_) {
    return ClientResponse<CapturePayloadSizeResponse>{ResponseStatus::kUnavailable, std::nullopt};
  }

  const std::int64_t wait_ms  = timeout_ms > 0 ? timeout_ms : 1;
  const auto         deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(wait_ms);

  if (!size_client_->wait_for_service(std::chrono::milliseconds(wait_ms))) {
    LogWarning("camera payload size 서비스 미준비");
    return ClientResponse<CapturePayloadSizeResponse>{ResponseStatus::kUnavailable, std::nullopt};
  }

  const auto remaining = deadline - std::chrono::steady_clock::now();
  if (remaining <= std::chrono::steady_clock::duration::zero()) {
    LogWarning("camera payload size 요청 시간 초과 (서비스 대기 후)");
    return ClientResponse<CapturePayloadSizeResponse>{ResponseStatus::kTransportError, std::nullopt};
  }

  auto ros_req = std::make_shared<QueryPayloadSizeSrv::Request>();

  LogInfo("camera payload size 요청 전송");
  auto fut = size_client_->async_send_request(ros_req);
  if (fut.wait_for(remaining) != std::future_status::ready) {
    size_client_->remove_pending_request(fut.request_id);
    LogWarning("camera payload size 응답 시간 초과");
    return ClientResponse<CapturePayloadSizeResponse>{ResponseStatus::kTransportError, std::nullopt};
  }

  const auto resp = fut.get();
  if (!resp) {
    LogWarning("camera payload size 응답 오류");
    return ClientResponse<CapturePayloadSizeResponse>{ResponseStatus::kTransportError, std::nullopt};
  }

  LogInfo("camera payload size 응답 수신 : error_code {}, bytes {}", static_cast<unsigned>(resp->error_code), resp->bytes);
  return ClientResponse<CapturePayloadSizeResponse>{ResponseStatus::kOk, CapturePayloadSizeResponse{resp->error_code, resp->bytes}};
}

auto CameraClientRos2::Impl::RequestCapture(const CaptureRequest& req) -> ClientResponse<CaptureResponse> {
  if (!capture_client_) {
    return ClientResponse<CaptureResponse>{ResponseStatus::kUnavailable, std::nullopt};
  }

  if (!capture_client_->service_is_ready()) {
    LogWarning("camera 촬영 서비스 미준비 : seat_id {}", req.seat_id);
    return ClientResponse<CaptureResponse>{ResponseStatus::kUnavailable, std::nullopt};
  }

  auto ros_req                  = std::make_shared<RequestCaptureSrv::Request>();
  ros_req->seat_id              = req.seat_id;
  ros_req->capture_handle.key   = req.capture_handle.key;
  ros_req->capture_handle.bytes = req.capture_handle.bytes;

  LogInfo("camera 촬영 요청 전송 : seat_id {}, capture_key {}, capture_bytes {}", req.seat_id, req.capture_handle.key, req.capture_handle.bytes);

  auto fut = capture_client_->async_send_request(ros_req);
  if (fut.wait_for(std::chrono::milliseconds(kRequestTimeoutMs)) != std::future_status::ready) {
    capture_client_->remove_pending_request(fut.request_id);
    LogWarning("camera 촬영 응답 시간 초과 : seat_id {}", req.seat_id);
    return ClientResponse<CaptureResponse>{ResponseStatus::kTransportError, std::nullopt};
  }

  const auto resp = fut.get();
  if (!resp) {
    LogWarning("camera 촬영 응답 오류 : seat_id {}", req.seat_id);
    return ClientResponse<CaptureResponse>{ResponseStatus::kTransportError, std::nullopt};
  }

  LogInfo("camera 촬영 응답 수신 : seat_id {}, error_code {}", req.seat_id, static_cast<unsigned>(resp->error_code));
  return ClientResponse<CaptureResponse>{ResponseStatus::kOk, CaptureResponse{resp->error_code}};
}

CameraClientRos2::CameraClientRos2(rclcpp::Node&                          node,
                                   std::shared_ptr<rclcpp::CallbackGroup> cb_group)
    : impl_(std::make_unique<Impl>(node,
                                   std::move(cb_group))) {}

CameraClientRos2::~CameraClientRos2() = default;

auto CameraClientRos2::QueryPayloadSize(const CapturePayloadSizeRequest& req,
                                        std::int64_t                     timeout_ms) -> ClientResponse<CapturePayloadSizeResponse> {
  return impl_->QueryPayloadSize(req, timeout_ms);
}

auto CameraClientRos2::RequestCapture(const CaptureRequest& req) -> ClientResponse<CaptureResponse> { return impl_->RequestCapture(req); }

} // namespace vision::ros2
