#include "client/segmentation-client-ros2.h"

#include <plaif_logger/logger.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <plaif_vision_msgs/srv/query_payload_size.hpp>
#include <plaif_vision_msgs/srv/request_segmentation.hpp>
#include <rclcpp/rclcpp.hpp>
#include <string>
#include <utility>

namespace vision::ros2 {

namespace {

using QueryPayloadSizeSrv    = plaif_vision_msgs::srv::QueryPayloadSize;
using RequestSegmentationSrv = plaif_vision_msgs::srv::RequestSegmentation;

constexpr const char*  kQueryPayloadSizeService = "vision/segmentation/query_payload_size";
constexpr const char*  kSegmentService          = "vision/segmentation/segment";
constexpr std::int64_t kRequestTimeoutMs        = 30000;
constexpr auto         kShutdownPollSlice       = std::chrono::milliseconds(50);

struct MaskPayloadSizeWaitState final {
  std::mutex                              mtx;
  std::condition_variable                 cv;
  bool                                    done{false};
  ClientResponse<MaskPayloadSizeResponse> result;
};

} // namespace

struct SegmentationClientRos2Impl final : std::enable_shared_from_this<SegmentationClientRos2Impl> {
  std::mutex                                        mtx_;
  rclcpp::Context::SharedPtr                        context_;
  rclcpp::Client<QueryPayloadSizeSrv>::SharedPtr    size_client_;
  rclcpp::Client<RequestSegmentationSrv>::SharedPtr segment_client_;
};

SegmentationClientRos2::SegmentationClientRos2(rclcpp::Node&                          node,
                                               std::shared_ptr<rclcpp::CallbackGroup> cb_group)
    : impl_(std::make_shared<SegmentationClientRos2Impl>()) {
  impl_->context_     = node.get_node_base_interface()->get_context();
  impl_->size_client_ = node.create_client<QueryPayloadSizeSrv>(
      kQueryPayloadSizeService,
      rclcpp::ServicesQoS(),
      cb_group);
  impl_->segment_client_ = node.create_client<RequestSegmentationSrv>(
      kSegmentService,
      rclcpp::ServicesQoS(),
      cb_group);
}

SegmentationClientRos2::~SegmentationClientRos2() {
  rclcpp::Client<QueryPayloadSizeSrv>::SharedPtr    size_client;
  rclcpp::Client<RequestSegmentationSrv>::SharedPtr segment_client;
  {
    std::lock_guard<std::mutex> lock(impl_->mtx_);
    size_client    = std::move(impl_->size_client_);
    segment_client = std::move(impl_->segment_client_);
  }
  segment_client.reset();
  size_client.reset();
}

auto SegmentationClientRos2::QueryPayloadSize(const MaskPayloadSizeRequest&,
                                              std::int64_t timeout_ms) -> ClientResponse<MaskPayloadSizeResponse> {
  rclcpp::Client<QueryPayloadSizeSrv>::SharedPtr size_client;
  {
    std::lock_guard<std::mutex> lock(impl_->mtx_);
    size_client = impl_->size_client_;
  }
  if (!size_client) {
    return ClientResponse<MaskPayloadSizeResponse>{ResponseStatus::kUnavailable, std::nullopt};
  }

  const std::int64_t wait_ms  = timeout_ms > 0 ? timeout_ms : 1;
  const auto         deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(wait_ms);

  if (!size_client->wait_for_service(std::chrono::milliseconds(wait_ms))) {
    LogWarning("segmentation payload size 서비스 미준비");
    return ClientResponse<MaskPayloadSizeResponse>{ResponseStatus::kUnavailable, std::nullopt};
  }

  const auto remaining = deadline - std::chrono::steady_clock::now();
  if (remaining <= std::chrono::steady_clock::duration::zero()) {
    LogWarning("segmentation payload size 요청 시간 초과 (서비스 대기 후)");
    return ClientResponse<MaskPayloadSizeResponse>{ResponseStatus::kTransportError, std::nullopt};
  }

  auto state   = std::make_shared<MaskPayloadSizeWaitState>();
  auto ros_req = std::make_shared<QueryPayloadSizeSrv::Request>();

  LogInfo("segmentation payload size 요청 전송");
  const auto pending = size_client->async_send_request(
      ros_req,
      [state](rclcpp::Client<QueryPayloadSizeSrv>::SharedFuture future) {
        ClientResponse<MaskPayloadSizeResponse> out;
        const auto                              resp = future.get();
        if (resp) {
          out.status = ResponseStatus::kOk;
          out.resp   = MaskPayloadSizeResponse{resp->error_code, resp->bytes};
        }
        {
          std::lock_guard<std::mutex> lock(state->mtx);
          state->result = std::move(out);
          state->done   = true;
        }
        state->cv.notify_one();
      });

  std::unique_lock<std::mutex> lock(state->mtx);
  while (!state->done) {
    if (!impl_->context_ || !impl_->context_->is_valid()) {
      lock.unlock();
      size_client->remove_pending_request(pending.request_id);
      LogWarning("segmentation payload size 응답 대기 중단 (ROS 종료)");
      return ClientResponse<MaskPayloadSizeResponse>{ResponseStatus::kUnavailable, std::nullopt};
    }
    const auto now = std::chrono::steady_clock::now();
    if (now >= deadline) {
      lock.unlock();
      size_client->remove_pending_request(pending.request_id);
      LogWarning("segmentation payload size 응답 시간 초과");
      return ClientResponse<MaskPayloadSizeResponse>{ResponseStatus::kTransportError, std::nullopt};
    }
    const auto wake_at = std::min(deadline, now + kShutdownPollSlice);
    state->cv.wait_until(lock, wake_at, [&state]() { return state->done; });
  }

  const auto result = std::move(state->result);
  lock.unlock();

  if (result.status == ResponseStatus::kOk && result.resp.has_value()) {
    LogInfo("segmentation payload size 응답 수신 : error_code {}, bytes {}",
            static_cast<unsigned>(result.resp->err_code),
            result.resp->bytes);
  } else {
    LogWarning("segmentation payload size 응답 오류");
  }
  return result;
}

auto SegmentationClientRos2::RequestSegmentation(const SegmentationRequest& req) -> ClientResponse<SegmentationResponse> {
  rclcpp::Client<RequestSegmentationSrv>::SharedPtr client;
  {
    std::lock_guard<std::mutex> lock(impl_->mtx_);
    client = impl_->segment_client_;
  }
  if (!client) {
    return ClientResponse<SegmentationResponse>{ResponseStatus::kUnavailable, std::nullopt};
  }

  if (!client->service_is_ready()) {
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

  auto future = client->async_send_request(ros_req);
  if (future.wait_for(std::chrono::milliseconds(kRequestTimeoutMs)) != std::future_status::ready) {
    client->remove_pending_request(future.request_id);
    LogWarning("segmentation 검출 응답 시간 초과 : seat_id {}", req.seat_id);
    return ClientResponse<SegmentationResponse>{ResponseStatus::kTransportError, std::nullopt};
  }

  const auto resp = future.get();
  if (!resp) {
    LogWarning("segmentation 검출 응답 오류 : seat_id {}", req.seat_id);
    return ClientResponse<SegmentationResponse>{ResponseStatus::kTransportError, std::nullopt};
  }

  LogInfo("segmentation 검출 응답 수신 : seat_id {}, error_code {}",
          req.seat_id,
          static_cast<unsigned>(resp->error_code));
  return ClientResponse<SegmentationResponse>{ResponseStatus::kOk, SegmentationResponse{resp->error_code}};
}

} // namespace vision::ros2
