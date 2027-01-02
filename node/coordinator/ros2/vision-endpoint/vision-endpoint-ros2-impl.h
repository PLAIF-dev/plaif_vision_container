#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <plaif_steam_msgs/action/request_route.hpp>
#include <rclcpp/rclcpp.hpp>
#include <rclcpp_action/rclcpp_action.hpp>

#include "vision-endpoint/vision-endpoint-ros2.h"

namespace vision::ros2 {

class VisionEndpointRos2::Impl final : public std::enable_shared_from_this<VisionEndpointRos2::Impl> {
 public:
  static auto Create(rclcpp::Node&                      node,
                     std::unique_ptr<IVisionController> ctrl) -> std::shared_ptr<Impl>;

  explicit Impl(std::unique_ptr<IVisionController> ctrl);

  auto Start() -> bool;
  auto Stop() -> void;
  auto Shutdown() -> void;

 private:
  using RequestRouteAction = plaif_steam_msgs::action::RequestRoute;
  using RouteGoalHandle    = rclcpp_action::ServerGoalHandle<RequestRouteAction>;
  using GoalUUID           = rclcpp_action::GoalUUID;
  using GoalResponse       = rclcpp_action::GoalResponse;
  using CancelResponse     = rclcpp_action::CancelResponse;

  enum class EndpointState : std::uint8_t {
    kStopped,
    kStarting,
    kRunning,
    kStopping,
    kDestroyed,
  };

  enum class GoalState : std::uint8_t {
    kPending,
    kActive,
    kDone,
  };

  enum class GoalRejectReason : std::uint8_t {
    kNone,
    kNotRunning,
    kBusy,
    kControllerRejected,
  };

  enum class CompleteOutcome : std::uint8_t {
    kIgnored,
    kSucceeded,
    kCanceled,
    kNotCanceling,
  };

  struct Goal final {
    GoalId                           id{0};
    GoalUUID                         uuid{};
    GoalState                        state{GoalState::kPending};
    std::shared_ptr<RouteGoalHandle> handle;
  };

  auto BindServer(rclcpp::Node& node) -> void;
  auto HandleGoal(const GoalUUID&                 uuid,
                  const RequestRouteAction::Goal& req) -> GoalResponse;
  auto HandleAccepted(const std::shared_ptr<RouteGoalHandle>& handle) -> void;
  auto HandleCancel(const GoalUUID& uuid) -> CancelResponse;
  auto PublishFeedback(GoalId id,
                       Stage  stage) -> void;
  auto CompleteGoal(GoalId             id,
                    const RouteResult& res) -> void;

  static auto BuildResultMessage(const RouteResult& res) -> std::shared_ptr<RequestRouteAction::Result>;

  std::mutex          mtx_;
  EndpointState       state_{EndpointState::kStopped};
  std::optional<Goal> goal_;
  GoalId              next_goal_id_{0};
  std::size_t         active_ctrl_calls_{0};

  std::unique_ptr<IVisionController>                   ctrl_;
  rclcpp::CallbackGroup::SharedPtr                     cb_group_;
  rclcpp_action::Server<RequestRouteAction>::SharedPtr action_server_;
};

} // namespace vision::ros2
