#include "client/segmentation-client-ros2.h"

#include <plaif_logger/logger.h>

#include <chrono>
#include <cstdint>
#include <future>
#include <memory>
#include <optional>
#include <plaif_vision_msgs/srv/query_payload_size.hpp>
#include <plaif_vision_msgs/srv/request_segmentation.hpp>
#include <rclcpp/rclcpp.hpp>
#include <string>
#include <utility>

#include "client/segmentation-client-ros2-impl.h"

namespace vision::ros2 {

namespace {

constexpr const char*  kQueryPayloadSizeService = "vision/segmentation/query_payload_size";
constexpr const char*  kSegmentService          = "vision/segmentation/segment";
constexpr std::int64_t kRequestTimeoutMs        = 30000;

} // namespace

SegmentationClientRos2::Impl::Impl(rclcpp::Node&                          node,
                                   std::shared_ptr<rclcpp::CallbackGroup> cb_group)
    : size_client_(node.create_client<QueryPayloadSizeSrv>(kQueryPayloadSizeService,
                                                           rclcpp::ServicesQoS(),
                                                           cb_group)),
      segment_client_(node.create_client<RequestSegmentationSrv>(kSegmentService,
                                                                 rclcpp::ServicesQoS(),
                                                                 cb_group)) {}

SegmentationClientRos2::Impl::~Impl() {
  segment_client_.reset();
  size_client_.reset();
}

auto SegmentationClientRos2::Impl::QueryPayloadSize(const MaskPayloadSizeRequest&,
                                                    std::int64_t timeout_ms) -> ClientResponse<MaskPayloadSizeResponse> {
  if (!size_client_) {
    return ClientResponse<MaskPayloadSizeResponse>{ResponseStatus::kUnavailable, std::nullopt};
  }

  const std::int64_t wait_ms  = timeout_ms > 0 ? timeout_ms : 1;
  const auto         deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(wait_ms);

  if (!size_client_->wait_for_service(std::chrono::milliseconds(wait_ms))) {
    LogWarning("segmentation payload size 서비스 미준비");
    return ClientResponse<MaskPayloadSizeResponse>{ResponseStatus::kUnavailable, std::nullopt};
  }

  const auto remaining = deadline - std::chrono::steady_clock::now();
  if (remaining <= std::chrono::steady_clock::duration::zero()) {
    LogWarning("segmentation payload size 요청 시간 초과 (서비스 대기 후)");
    return ClientResponse<MaskPayloadSizeResponse>{ResponseStatus::kTransportError, std::nullopt};
  }

  auto ros_req = std::make_shared<QueryPayloadSizeSrv::Request>();

  LogInfo("segmentation payload size 요청 전송");
  auto fut = size_client_->async_send_request(ros_req);
  if (fut.wait_for(remaining) != std::future_status::ready) {
    size_client_->remove_pending_request(fut.request_id);
    LogWarning("segmentation payload size 응답 시간 초과");
    return ClientResponse<MaskPayloadSizeResponse>{ResponseStatus::kTransportError, std::nullopt};
  }

  const auto resp = fut.get();
  if (!resp) {
    LogWarning("segmentation payload size 응답 오류");
    return ClientResponse<MaskPayloadSizeResponse>{ResponseStatus::kTransportError, std::nullopt};
  }

  LogInfo("segmentation payload size 응답 수신 : error_code {}, bytes {}", static_cast<unsigned>(resp->error_code), resp->bytes);
  return ClientResponse<MaskPayloadSizeResponse>{ResponseStatus::kOk, MaskPayloadSizeResponse{resp->error_code, resp->bytes}};
}

auto SegmentationClientRos2::Impl::RequestSegmentation(const SegmentationRequest& req) -> ClientResponse<SegmentationResponse> {
  if (!segment_client_) {
    return ClientResponse<SegmentationResponse>{ResponseStatus::kUnavailable, std::nullopt};
  }

  if (!segment_client_->service_is_ready()) {
    LogWarning("segmentation 검출 서비스 미준비 : seat_id {}", req.seat_id);
    return ClientResponse<SegmentationResponse>{ResponseStatus::kUnavailable, std::nullopt};
  }

  auto ros_req                  = std::make_shared<RequestSegmentationSrv::Request>();
  ros_req->seat_id              = req.seat_id;
  ros_req->capture_handle.key   = req.capture_handle.key;
  ros_req->capture_handle.bytes = req.capture_handle.bytes;
  ros_req->mask_handle.key      = req.mask_handle.key;
  ros_req->mask_handle.bytes    = req.mask_handle.bytes;

  LogInfo("segmentation 검출 요청 전송 : seat_id {}, capture_key {}, capture_bytes {}, mask_key {}, mask_bytes {}",
          req.seat_id,
          req.capture_handle.key,
          req.capture_handle.bytes,
          req.mask_handle.key,
          req.mask_handle.bytes);

  auto fut = segment_client_->async_send_request(ros_req);
  if (fut.wait_for(std::chrono::milliseconds(kRequestTimeoutMs)) != std::future_status::ready) {
    segment_client_->remove_pending_request(fut.request_id);
    LogWarning("segmentation 검출 응답 시간 초과 : seat_id {}", req.seat_id);
    return ClientResponse<SegmentationResponse>{ResponseStatus::kTransportError, std::nullopt};
  }

  const auto resp = fut.get();
  if (!resp) {
    LogWarning("segmentation 검출 응답 오류 : seat_id {}", req.seat_id);
    return ClientResponse<SegmentationResponse>{ResponseStatus::kTransportError, std::nullopt};
  }

  LogInfo("segmentation 검출 응답 수신 : seat_id {}, error_code {}", req.seat_id, static_cast<unsigned>(resp->error_code));
  return ClientResponse<SegmentationResponse>{ResponseStatus::kOk, SegmentationResponse{resp->error_code}};
}

SegmentationClientRos2::SegmentationClientRos2(rclcpp::Node&                          node,
                                               std::shared_ptr<rclcpp::CallbackGroup> cb_group)
    : impl_(std::make_unique<Impl>(node,
                                   std::move(cb_group))) {}

SegmentationClientRos2::~SegmentationClientRos2() = default;

auto SegmentationClientRos2::QueryPayloadSize(const MaskPayloadSizeRequest& req,
                                              std::int64_t                  timeout_ms) -> ClientResponse<MaskPayloadSizeResponse> {
  return impl_->QueryPayloadSize(req, timeout_ms);
}

auto SegmentationClientRos2::RequestSegmentation(const SegmentationRequest& req) -> ClientResponse<SegmentationResponse> { return impl_->RequestSegmentation(req); }

} // namespace vision::ros2
