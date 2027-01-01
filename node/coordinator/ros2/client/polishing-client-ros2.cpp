#include "client/polishing-client-ros2.h"

#include <plaif_logger/logger.h>

#include <chrono>
#include <cstdint>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <plaif_vision_msgs/srv/request_polishing.hpp>
#include <rclcpp/rclcpp.hpp>
#include <string>
#include <utility>
#include <vector>

namespace vision::ros2 {

namespace {

using RequestPolishingSrv = plaif_vision_msgs::srv::RequestPolishing;

constexpr const char*  kPlanService      = "vision/polishing/plan";
constexpr std::int64_t kRequestTimeoutMs = 30000;

} // namespace

struct PolishingClientRos2Impl final : std::enable_shared_from_this<PolishingClientRos2Impl> {
  std::mutex                                     mtx_;
  rclcpp::Client<RequestPolishingSrv>::SharedPtr plan_client_;
};

PolishingClientRos2::PolishingClientRos2(rclcpp::Node&                          node,
                                         std::shared_ptr<rclcpp::CallbackGroup> cb_group)
    : impl_(std::make_shared<PolishingClientRos2Impl>()) {
  impl_->plan_client_ = node.create_client<RequestPolishingSrv>(
      kPlanService,
      rclcpp::ServicesQoS(),
      cb_group);
}

PolishingClientRos2::~PolishingClientRos2() {
  rclcpp::Client<RequestPolishingSrv>::SharedPtr plan_client;
  {
    std::lock_guard<std::mutex> lock(impl_->mtx_);
    plan_client = std::move(impl_->plan_client_);
  }
  plan_client.reset();
}

auto PolishingClientRos2::RequestPolishing(const PolishingRequest& req) -> ClientResponse<PolishingResponse> {
  rclcpp::Client<RequestPolishingSrv>::SharedPtr client;
  {
    std::lock_guard<std::mutex> lock(impl_->mtx_);
    client = impl_->plan_client_;
  }
  if (!client) {
    return ClientResponse<PolishingResponse>{ResponseStatus::kUnavailable, std::nullopt};
  }

  if (!client->service_is_ready()) {
    LogWarning("polishing 경로 서비스 미준비 : seat_id {}", req.seat.seat_id);
    return ClientResponse<PolishingResponse>{ResponseStatus::kUnavailable, std::nullopt};
  }

  auto ros_req                  = std::make_shared<RequestPolishingSrv::Request>();
  ros_req->seat.seat_id         = req.seat.seat_id;
  ros_req->seat.model           = req.seat.model;
  ros_req->seat.drive_type      = req.seat.drive_type;
  ros_req->seat.side            = req.seat.side;
  ros_req->seat.material        = req.seat.material;
  ros_req->capture_handle.key   = req.capture_handle.key;
  ros_req->capture_handle.bytes = req.capture_handle.bytes;
  ros_req->mask_handle.key      = req.mask_handle.key;
  ros_req->mask_handle.bytes    = req.mask_handle.bytes;

  LogInfo("polishing 경로 요청 전송 : seat_id {}, capture_key {}, capture_bytes {}, mask_key {}, mask_bytes {}",
          req.seat.seat_id,
          req.capture_handle.key,
          req.capture_handle.bytes,
          req.mask_handle.key,
          req.mask_handle.bytes);

  auto future = client->async_send_request(ros_req);
  if (future.wait_for(std::chrono::milliseconds(kRequestTimeoutMs)) != std::future_status::ready) {
    client->remove_pending_request(future.request_id);
    LogWarning("polishing 경로 응답 시간 초과 : seat_id {}", req.seat.seat_id);
    return ClientResponse<PolishingResponse>{ResponseStatus::kTransportError, std::nullopt};
  }

  const auto resp = future.get();
  if (!resp) {
    LogWarning("polishing 경로 응답 오류 : seat_id {}", req.seat.seat_id);
    return ClientResponse<PolishingResponse>{ResponseStatus::kTransportError, std::nullopt};
  }

  PolishingResponse payload;
  payload.err_code = resp->error_code;
  payload.routes.reserve(resp->routes.size());
  for (const auto& route : resp->routes) {
    payload.routes.push_back(CellRoute{route.cell, route.route_json});
  }
  LogInfo("polishing 경로 응답 수신 : seat_id {}, error_code {}, routes {}",
          req.seat.seat_id,
          static_cast<unsigned>(payload.err_code),
          payload.routes.size());
  return ClientResponse<PolishingResponse>{ResponseStatus::kOk, std::move(payload)};
}

} // namespace vision::ros2
