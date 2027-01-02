#include "client/polishing-client-ros2.h"

#include <plaif_logger/logger.h>

#include <chrono>
#include <cstdint>
#include <future>
#include <memory>
#include <optional>
#include <plaif_vision_msgs/srv/request_polishing.hpp>
#include <rclcpp/rclcpp.hpp>
#include <string>
#include <utility>
#include <vector>

#include "client/polishing-client-ros2-impl.h"

namespace vision::ros2 {

namespace {

constexpr const char*  kPlanService      = "vision/polishing/plan";
constexpr std::int64_t kRequestTimeoutMs = 30000;

} // namespace

PolishingClientRos2::Impl::Impl(rclcpp::Node&                          node,
                                std::shared_ptr<rclcpp::CallbackGroup> cb_group)
    : plan_client_(node.create_client<RequestPolishingSrv>(kPlanService,
                                                           rclcpp::ServicesQoS(),
                                                           cb_group)) {}

PolishingClientRos2::Impl::~Impl() { plan_client_.reset(); }

auto PolishingClientRos2::Impl::RequestPolishing(const PolishingRequest& req) -> ClientResponse<PolishingResponse> {
  if (!plan_client_) {
    return ClientResponse<PolishingResponse>{ResponseStatus::kUnavailable, std::nullopt};
  }

  if (!plan_client_->service_is_ready()) {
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

  auto fut = plan_client_->async_send_request(ros_req);
  if (fut.wait_for(std::chrono::milliseconds(kRequestTimeoutMs)) != std::future_status::ready) {
    plan_client_->remove_pending_request(fut.request_id);
    LogWarning("polishing 경로 응답 시간 초과 : seat_id {}", req.seat.seat_id);
    return ClientResponse<PolishingResponse>{ResponseStatus::kTransportError, std::nullopt};
  }

  const auto resp = fut.get();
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
  LogInfo("polishing 경로 응답 수신 : seat_id {}, error_code {}, routes {}", req.seat.seat_id, static_cast<unsigned>(payload.err_code), payload.routes.size());
  return ClientResponse<PolishingResponse>{ResponseStatus::kOk, std::move(payload)};
}

PolishingClientRos2::PolishingClientRos2(rclcpp::Node&                          node,
                                         std::shared_ptr<rclcpp::CallbackGroup> cb_group)
    : impl_(std::make_unique<Impl>(node,
                                   std::move(cb_group))) {}

PolishingClientRos2::~PolishingClientRos2() = default;

auto PolishingClientRos2::RequestPolishing(const PolishingRequest& req) -> ClientResponse<PolishingResponse> { return impl_->RequestPolishing(req); }

} // namespace vision::ros2
