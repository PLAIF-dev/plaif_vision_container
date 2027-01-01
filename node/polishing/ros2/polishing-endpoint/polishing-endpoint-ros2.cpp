#include "polishing-endpoint/polishing-endpoint-ros2.h"

#include <plaif_logger/logger.h>

#include <memory>
#include <plaif_steam_msgs/msg/cell_route.hpp>
#include <plaif_vision_msgs/srv/request_polishing.hpp>
#include <rclcpp/rclcpp.hpp>
#include <utility>

namespace vision::ros2 {

namespace {

using RequestPolishingSrv = plaif_vision_msgs::srv::RequestPolishing;
using CellRouteMsg        = plaif_steam_msgs::msg::CellRoute;

constexpr const char* kPlanService = "vision/polishing/plan";

} // namespace

struct PolishingEndpointRos2Impl final {
  rclcpp::CallbackGroup::SharedPtr                cb_group_;
  rclcpp::Service<RequestPolishingSrv>::SharedPtr plan_service_;
};

PolishingEndpointRos2::PolishingEndpointRos2(rclcpp::Node& node)
    : impl_(std::make_shared<PolishingEndpointRos2Impl>()) {
  impl_->cb_group_ = node.create_callback_group(rclcpp::CallbackGroupType::Reentrant);

  impl_->plan_service_ = node.create_service<RequestPolishingSrv>(
      kPlanService,
      [](const std::shared_ptr<RequestPolishingSrv::Request>&  req,
         const std::shared_ptr<RequestPolishingSrv::Response>& resp) {
        resp->error_code = 0u;
        CellRouteMsg r1;
        r1.cell       = "robot_1";
        r1.route_json = R"({"columns":[]})";
        CellRouteMsg r2;
        r2.cell       = "robot_2";
        r2.route_json = R"({"columns":[]})";
        resp->routes.push_back(std::move(r1));
        resp->routes.push_back(std::move(r2));
        LogInfo("polishing 경로 요청 수신 : seat_id {}, model {}, drive_type {}, side {}, material {}, capture_key {}, capture_bytes {}, mask_key {}, mask_bytes {}",
                req->seat.seat_id,
                static_cast<unsigned>(req->seat.model),
                static_cast<unsigned>(req->seat.drive_type),
                static_cast<unsigned>(req->seat.side),
                static_cast<unsigned>(req->seat.material),
                req->capture_handle.key,
                req->capture_handle.bytes,
                req->mask_handle.key,
                req->mask_handle.bytes);
      },
      rclcpp::ServicesQoS(),
      impl_->cb_group_);

  LogInfo("polishing 서비스 서버 시작 : {}", kPlanService);
}

PolishingEndpointRos2::~PolishingEndpointRos2() {
  auto plan_service = std::move(impl_->plan_service_);
  auto cb_group     = std::move(impl_->cb_group_);
  plan_service.reset();
  cb_group.reset();
  LogInfo("polishing 서비스 서버 종료");
}

} // namespace vision::ros2
