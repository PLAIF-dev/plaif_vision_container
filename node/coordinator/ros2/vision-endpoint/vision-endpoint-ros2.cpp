#include "vision-endpoint/vision-endpoint-ros2.h"

#include <memory>
#include <plaif_steam_msgs/action/request_route.hpp>
#include <rclcpp/rclcpp.hpp>
#include <rclcpp_action/rclcpp_action.hpp>
#include <string>
#include <utility>

namespace vision::ros2 {

namespace {
using RequestRouteAction = plaif_steam_msgs::action::RequestRoute;
using RouteGoalHandle = rclcpp_action::ServerGoalHandle<RequestRouteAction>;
} // namespace

struct VisionEndpointRos2::Impl {
  rclcpp::CallbackGroup::SharedPtr cb_group;
  rclcpp_action::Server<RequestRouteAction>::SharedPtr action_server;
};

VisionEndpointRos2::VisionEndpointRos2(rclcpp::Node &node, std::string,
                                       std::unique_ptr<IVisionController> ctrl)
    : impl_(std::make_unique<Impl>()), ctrl_(std::move(ctrl)) {
  impl_->cb_group =
      node.create_callback_group(rclcpp::CallbackGroupType::Reentrant);
  impl_->action_server = rclcpp_action::create_server<RequestRouteAction>(
      &node, "camera/request_route",
      [](const rclcpp_action::GoalUUID &,
         const std::shared_ptr<const RequestRouteAction::Goal> &) {
        return rclcpp_action::GoalResponse::REJECT;
      },
      [](const std::shared_ptr<RouteGoalHandle> &) {
        return rclcpp_action::CancelResponse::REJECT;
      },
      [](const std::shared_ptr<RouteGoalHandle> &) {},
      rcl_action_server_get_default_options(), impl_->cb_group);
}

VisionEndpointRos2::~VisionEndpointRos2() = default;

auto VisionEndpointRos2::Start() -> bool { return false; }

auto VisionEndpointRos2::Stop() -> void {}

} // namespace vision::ros2
