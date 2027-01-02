#include "vision-endpoint/vision-endpoint-ros2.h"

#include <plaif_logger/logger.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <plaif_steam_msgs/action/request_route.hpp>
#include <rclcpp/rclcpp.hpp>
#include <rclcpp_action/rclcpp_action.hpp>
#include <string>
#include <thread>
#include <utility>

#include "vision-endpoint/vision-endpoint-ros2-impl.h"

namespace vision::ros2 {

auto VisionEndpointRos2::Impl::Create(rclcpp::Node&                      node,
                                      std::unique_ptr<IVisionController> ctrl) -> std::shared_ptr<Impl> {
  auto impl = std::make_shared<Impl>(std::move(ctrl));
  impl->BindServer(node);
  return impl;
}

VisionEndpointRos2::Impl::Impl(std::unique_ptr<IVisionController> ctrl)
    : ctrl_(std::move(ctrl)) {}

auto VisionEndpointRos2::Impl::BindServer(rclcpp::Node& node) -> void {
  cb_group_       = node.create_callback_group(rclcpp::CallbackGroupType::Reentrant);
  const auto weak = weak_from_this();

  action_server_ = rclcpp_action::create_server<RequestRouteAction>(
      &node,
      "camera/request_route",
      [weak](const GoalUUID& uuid, const std::shared_ptr<const RequestRouteAction::Goal>& goal) {
        const auto impl = weak.lock();
        if (!impl || !goal) {
          return GoalResponse::REJECT;
        }
        return impl->HandleGoal(uuid, *goal);
      },
      [weak](const std::shared_ptr<RouteGoalHandle>& handle) {
        const auto impl = weak.lock();
        if (!impl || !handle) {
          return CancelResponse::REJECT;
        }
        return impl->HandleCancel(handle->get_goal_id());
      },
      [weak](const std::shared_ptr<RouteGoalHandle>& handle) {
        const auto impl = weak.lock();
        if (!impl || !handle) {
          return;
        }
        impl->HandleAccepted(handle);
      },
      rcl_action_server_get_default_options(),
      cb_group_);
}

auto VisionEndpointRos2::Impl::Start() -> bool {
  bool can_start = false;
  {
    std::lock_guard<std::mutex> lock(mtx_);
    if (state_ == EndpointState::kStopped && ctrl_) {
      state_    = EndpointState::kStarting;
      can_start = true;
    }
  }

  if (!can_start) {
    LogWarning("action server 시작 거절 : 이미 실행 중이거나 controller 없음");
    return false;
  }

  const bool ok = ctrl_->Initialize();

  {
    std::lock_guard<std::mutex> lock(mtx_);
    state_ = ok ? EndpointState::kRunning : EndpointState::kStopped;
  }

  if (ok) {
    LogInfo("action server 시작 : camera/request_route");
  } else {
    LogError("action server 시작 실패 : controller 초기화 실패");
  }

  return ok;
}

auto VisionEndpointRos2::Impl::Stop() -> void {
  while (true) {
    {
      std::lock_guard<std::mutex> lock(mtx_);
      if (state_ == EndpointState::kRunning) {
        state_ = EndpointState::kStopping;
        break;
      }
      if (state_ != EndpointState::kStarting && state_ != EndpointState::kStopping) {
        return;
      }
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }

  LogInfo("action server 중지 시작 : camera/request_route");

  while (true) {
    {
      std::lock_guard<std::mutex> lock(mtx_);
      if (active_ctrl_calls_ == 0u) {
        break;
      }
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }

  ctrl_->Deinitialize();

  std::optional<Goal> goal;
  {
    std::lock_guard<std::mutex> lock(mtx_);
    goal = std::move(goal_);
    goal_.reset();
    state_ = EndpointState::kStopped;
  }

  goal.reset();
  LogInfo("action server 중지 완료 : camera/request_route");
}

auto VisionEndpointRos2::Impl::Shutdown() -> void {
  Stop();

  std::unique_ptr<IVisionController>                   ctrl;
  std::optional<Goal>                                  goal;
  rclcpp_action::Server<RequestRouteAction>::SharedPtr action_server;
  rclcpp::CallbackGroup::SharedPtr                     cb_group;

  {
    std::lock_guard<std::mutex> lock(mtx_);
    state_ = EndpointState::kDestroyed;
    ctrl   = std::move(ctrl_);
    goal   = std::move(goal_);
    goal_.reset();
    action_server = std::move(action_server_);
    cb_group      = std::move(cb_group_);
  }

  ctrl.reset();
  goal.reset();
  action_server.reset();
  cb_group.reset();
}

auto VisionEndpointRos2::Impl::HandleGoal(const GoalUUID&                 uuid,
                                          const RequestRouteAction::Goal& req) -> GoalResponse {
  SeatInfo seat;
  seat.seat_id    = req.seat.seat_id;
  seat.model      = req.seat.model;
  seat.drive_type = req.seat.drive_type;
  seat.side       = req.seat.side;
  seat.material   = req.seat.material;

  GoalRejectReason reject_reason = GoalRejectReason::kNone;
  GoalId           accepted_id{0};
  {
    std::lock_guard<std::mutex> lock(mtx_);
    if (state_ != EndpointState::kRunning || !ctrl_) {
      reject_reason = GoalRejectReason::kNotRunning;
    } else if (goal_.has_value() && goal_->state != GoalState::kDone) {
      reject_reason = GoalRejectReason::kBusy;
    } else {
      const GoalId id = next_goal_id_ + 1u;
      if (!ctrl_->TryAcceptGoal(id, seat)) {
        reject_reason = GoalRejectReason::kControllerRejected;
      } else {
        next_goal_id_ = id;
        goal_         = Goal{id, uuid, GoalState::kPending, {}};
        accepted_id   = id;
      }
    }
  }

  switch (reject_reason) {
    case GoalRejectReason::kNone:
      LogInfo("goal 수락 : goal_id {}, seat_id {}, model {}, drive_type {}, side {}, material {}",
              accepted_id,
              seat.seat_id,
              static_cast<unsigned>(seat.model),
              static_cast<unsigned>(seat.drive_type),
              static_cast<unsigned>(seat.side),
              static_cast<unsigned>(seat.material));
      return GoalResponse::ACCEPT_AND_EXECUTE;
    case GoalRejectReason::kNotRunning:
      LogWarning("goal 거절 (미기동) : seat_id {}", seat.seat_id);
      return GoalResponse::REJECT;
    case GoalRejectReason::kBusy:
      LogWarning("goal 거절 (처리 중) : seat_id {}", seat.seat_id);
      return GoalResponse::REJECT;
    case GoalRejectReason::kControllerRejected:
      LogWarning("goal 거절 (controller) : seat_id {}", seat.seat_id);
      return GoalResponse::REJECT;
  }
  return GoalResponse::REJECT;
}

auto VisionEndpointRos2::Impl::HandleAccepted(const std::shared_ptr<RouteGoalHandle>& handle) -> void {
  GoalId goal_id{0};
  {
    std::lock_guard<std::mutex> lock(mtx_);
    if (state_ != EndpointState::kRunning || !ctrl_ || !goal_.has_value() || goal_->uuid != handle->get_goal_id() || goal_->state != GoalState::kPending) {
      goal_id = 0;
    } else {
      goal_->handle = handle;
      goal_->state  = GoalState::kActive;
      goal_id       = goal_->id;
      ++active_ctrl_calls_;
    }
  }

  if (goal_id == 0u) {
    LogWarning("goal 실행 무시 : 상태 불일치");
    return;
  }

  LogInfo("goal 실행 시작 : goal_id {}", goal_id);
  const auto weak = weak_from_this();

  ctrl_->StartGoal(
      goal_id,
      [weak, goal_id](Stage stage) {
        const auto impl = weak.lock();
        if (impl) {
          impl->PublishFeedback(goal_id, stage);
        }
      },
      [weak, goal_id](const RouteResult& res) {
        const auto impl = weak.lock();
        if (impl) {
          impl->CompleteGoal(goal_id, res);
        }
      });

  {
    std::lock_guard<std::mutex> lock(mtx_);
    --active_ctrl_calls_;
  }
}

auto VisionEndpointRos2::Impl::HandleCancel(const GoalUUID& uuid) -> CancelResponse {
  GoalId goal_id{0};
  {
    std::lock_guard<std::mutex> lock(mtx_);
    if (state_ != EndpointState::kRunning || !ctrl_ || !goal_.has_value() || goal_->uuid != uuid || goal_->state != GoalState::kActive) {
      goal_id = 0;
    } else {
      goal_id = goal_->id;
      ++active_ctrl_calls_;
    }
  }

  if (goal_id == 0u) {
    LogWarning("cancel 거절 : 활성 goal 없음");
    return CancelResponse::REJECT;
  }

  const bool accepted = ctrl_->CancelGoal(goal_id);

  {
    std::lock_guard<std::mutex> lock(mtx_);
    --active_ctrl_calls_;
  }

  if (accepted) {
    LogInfo("cancel 수락 : goal_id {}", goal_id);
    return CancelResponse::ACCEPT;
  }
  LogWarning("cancel 거절 (controller) : goal_id {}", goal_id);
  return CancelResponse::REJECT;
}

auto VisionEndpointRos2::Impl::PublishFeedback(GoalId id,
                                               Stage  stage) -> void {
  bool published = false;
  {
    std::lock_guard<std::mutex> lock(mtx_);
    if (goal_.has_value() && goal_->id == id && goal_->state == GoalState::kActive && goal_->handle && goal_->handle->is_executing()) {
      auto msg   = std::make_shared<RequestRouteAction::Feedback>();
      msg->stage = static_cast<std::uint8_t>(stage);
      goal_->handle->publish_feedback(msg);
      published = true;
    }
  }

  if (published) {
    LogInfo("feedback 발행 : goal_id {}, stage {}", id, static_cast<unsigned>(stage));
  }
}

auto VisionEndpointRos2::Impl::CompleteGoal(GoalId             id,
                                            const RouteResult& res) -> void {
  CompleteOutcome outcome = CompleteOutcome::kIgnored;
  {
    std::lock_guard<std::mutex> lock(mtx_);
    if (goal_.has_value() && goal_->id == id && goal_->state == GoalState::kActive && goal_->handle) {
      auto handle  = std::move(goal_->handle);
      goal_->state = GoalState::kDone;
      if (res.res == ActionResult::kSucceeded) {
        handle->succeed(BuildResultMessage(res));
        outcome = CompleteOutcome::kSucceeded;
      } else if (handle->is_canceling()) {
        handle->canceled(BuildResultMessage(res));
        outcome = CompleteOutcome::kCanceled;
      } else {
        outcome = CompleteOutcome::kNotCanceling;
      }
      handle.reset();
    }
  }

  switch (outcome) {
    case CompleteOutcome::kIgnored:
      return;
    case CompleteOutcome::kSucceeded:
      if (res.err_code == 0u) {
        LogInfo("goal 완료 : goal_id {}, error_code 0, routes {}", id, res.routes.size());
      } else {
        LogWarning("goal 완료 (에러) : goal_id {}, error_code {}, routes {}", id, static_cast<unsigned>(res.err_code), res.routes.size());
      }
      return;
    case CompleteOutcome::kCanceled:
      LogInfo("goal 취소 완료 : goal_id {}, error_code {}", id, static_cast<unsigned>(res.err_code));
      return;
    case CompleteOutcome::kNotCanceling:
      LogWarning("goal 취소 완료 무시 (비취소 상태) : goal_id {}", id);
      return;
  }
}

auto VisionEndpointRos2::Impl::BuildResultMessage(const RouteResult& res) -> std::shared_ptr<RequestRouteAction::Result> {
  auto msg        = std::make_shared<RequestRouteAction::Result>();
  msg->error_code = res.err_code;
  msg->routes.reserve(res.routes.size());
  for (const auto& route : res.routes) {
    auto& cell_route      = msg->routes.emplace_back();
    cell_route.cell       = route.cell;
    cell_route.route_json = route.route_json;
  }
  return msg;
}

VisionEndpointRos2::VisionEndpointRos2(rclcpp::Node& node,
                                       std::string,
                                       std::unique_ptr<IVisionController> ctrl)
    : impl_(Impl::Create(node,
                         std::move(ctrl))) {}

VisionEndpointRos2::~VisionEndpointRos2() { impl_->Shutdown(); }

auto VisionEndpointRos2::Start() -> bool { return impl_->Start(); }

auto VisionEndpointRos2::Stop() -> void { impl_->Stop(); }

} // namespace vision::ros2
