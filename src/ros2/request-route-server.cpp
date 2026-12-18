#include <plaif_logger/logger.h>
#include <plaif_vision_container/request-route-server.h>
#include <rclcpp_action/rclcpp_action.hpp>

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

#include "convert.h"

namespace plaif_vision_container {

namespace {

enum class ActionWorkerState : std::uint8_t {
  kIdle = 0,
  kExecuting = 1,
  kFaultLatched = 2,
  kStopping = 3,
  kStoppedAfterFault = 4,
};

auto IsWorkerStopping(ActionWorkerState state) noexcept -> bool {
  return state == ActionWorkerState::kStopping || state == ActionWorkerState::kStoppedAfterFault;
}

auto IsFaultLatchedState(ActionWorkerState state) noexcept -> bool {
  return state == ActionWorkerState::kFaultLatched || state == ActionWorkerState::kStoppedAfterFault;
}

}

class GoalFeedbackStageReporter final : public IStageReporter {
 public:
  using GoalHandle = rclcpp_action::ServerGoalHandle<RequestRouteServer::RequestRoute>;

  GoalFeedbackStageReporter(std::shared_ptr<GoalHandle> goal_handle,
                            std::function<void()> post_publish_settle)
      : goal_handle_(std::move(goal_handle)),
        post_publish_settle_(std::move(post_publish_settle)) {}

  auto OnStageStarted(const std::string& seat_id,
                      const VisionStageProgress& progress) -> void override {
    if (goal_handle_ == nullptr) {
      return;
    }
    auto feedback = std::make_shared<RequestRouteServer::RequestRoute::Feedback>(ToFeedbackMsg(progress));
    goal_handle_->publish_feedback(feedback);
    LogInfo("[Action Feedback] action={} seat_id={} step={}/{} stage={} key={} label={} detail={}",
            kRequestRouteActionName,
            seat_id,
            progress.stage_code,
            progress.total_stages,
            feedback->stage,
            progress.stage_key,
            progress.stage_label,
            progress.stage_detail);
    if (post_publish_settle_) {
      post_publish_settle_();
    }
  }

 private:
  std::shared_ptr<GoalHandle> goal_handle_;
  std::function<void()> post_publish_settle_;
};

class RequestRouteServerImpl final {
 public:
  using RequestRoute = RequestRouteServer::RequestRoute;
  using GoalHandle = rclcpp_action::ServerGoalHandle<RequestRoute>;

  RequestRouteServerImpl(rclcpp::Node& node,
                         std::shared_ptr<VisionSession> session,
                         RequestRouteServerCfg server_cfg)
      : session_(std::move(session)),
        server_cfg_(std::move(server_cfg)) {
    LogInfo("plaif_vision_container action={} config_dir={} use_logging_stubs={}",
            kRequestRouteActionName,
            server_cfg_.config_dir,
            server_cfg_.use_logging_stubs);
    worker_thread_ = std::thread(&RequestRouteServerImpl::WorkerLoop, this);
    action_server_ = rclcpp_action::create_server<RequestRoute>(
        node.get_node_base_interface(),
        node.get_node_clock_interface(),
        node.get_node_logging_interface(),
        node.get_node_waitables_interface(),
        kRequestRouteActionName,
        std::bind(&RequestRouteServerImpl::HandleGoal, this, std::placeholders::_1, std::placeholders::_2),
        std::bind(&RequestRouteServerImpl::HandleCancel, this, std::placeholders::_1),
        std::bind(&RequestRouteServerImpl::HandleAccepted, this, std::placeholders::_1));
    LogInfo("action server ready: {}", kRequestRouteActionName);
  }

  ~RequestRouteServerImpl() { Shutdown(); }

  auto Shutdown() -> void {
    {
      std::lock_guard<std::mutex> lock(goal_mtx_);
      worker_state_ = IsFaultLatchedState(worker_state_) ? ActionWorkerState::kStoppedAfterFault : ActionWorkerState::kStopping;
    }
    goal_cv_.notify_all();
    if (worker_thread_.joinable()) {
      worker_thread_.join();
    }
  }

  auto RestartRequested() const noexcept -> bool {
    std::lock_guard<std::mutex> lock(goal_mtx_);
    return IsFaultLatchedState(worker_state_);
  }

 private:
  auto HandleGoal(const rclcpp_action::GoalUUID&,
                  std::shared_ptr<const RequestRoute::Goal> goal) -> rclcpp_action::GoalResponse {
    std::lock_guard<std::mutex> lock(goal_mtx_);
    if (worker_state_ != ActionWorkerState::kIdle) {
      const char* reason = IsFaultLatchedState(worker_state_) ? "fault_restart_pending" : "busy_or_stopping";
      LogWarning("[Action Goal Rejected] action={} reason={} seat_id={}",
                 kRequestRouteActionName,
                 reason,
                 goal != nullptr ? goal->seat.seat_id : "");
      return rclcpp_action::GoalResponse::REJECT;
    }
    worker_state_ = ActionWorkerState::kExecuting;
    if (goal != nullptr) {
      LogInfo("[Action Goal Accepted] action={} seat_id={} model={} drive_type={} side={} material={}",
              kRequestRouteActionName,
              goal->seat.seat_id,
              goal->seat.model,
              goal->seat.drive_type,
              goal->seat.side,
              goal->seat.material);
    }
    return rclcpp_action::GoalResponse::ACCEPT_AND_EXECUTE;
  }

  auto HandleCancel(std::shared_ptr<GoalHandle>) -> rclcpp_action::CancelResponse {
    LogWarning("[Action Cancel Rejected] action={}", kRequestRouteActionName);
    return rclcpp_action::CancelResponse::REJECT;
  }

  auto HandleAccepted(std::shared_ptr<GoalHandle> goal_handle) -> void {
    {
      std::lock_guard<std::mutex> lock(goal_mtx_);
      pending_goal_ = std::move(goal_handle);
    }
    goal_cv_.notify_one();
  }

  auto WorkerLoop() -> void {
    for (;;) {
      std::shared_ptr<GoalHandle> goal_handle;
      {
        std::unique_lock<std::mutex> lock(goal_mtx_);
        goal_cv_.wait(lock, [this]() { return IsWorkerStopping(worker_state_) || pending_goal_ != nullptr; });
        if (IsWorkerStopping(worker_state_) && pending_goal_ == nullptr) {
          return;
        }
        goal_handle = std::move(pending_goal_);
      }
      ExecuteGoal(std::move(goal_handle));
    }
  }

  auto WaitInterruptibleMs(std::int64_t wait_ms) -> void {
    std::unique_lock<std::mutex> lock(goal_mtx_);
    if (IsWorkerStopping(worker_state_)) {
      return;
    }
    if (wait_ms <= 0) {
      goal_cv_.wait_for(lock, std::chrono::nanoseconds(1), [this]() { return IsWorkerStopping(worker_state_); });
      return;
    }
    goal_cv_.wait_for(lock, std::chrono::milliseconds(wait_ms), [this]() { return IsWorkerStopping(worker_state_); });
  }

  auto ExecuteGoal(std::shared_ptr<GoalHandle> goal_handle) -> void {
    const auto goal = goal_handle->get_goal();
    const SeatSpec seat = ToSeatSpec(goal->seat);

    WaitInterruptibleMs(server_cfg_.goal_accept_settle_ms);
    GoalFeedbackStageReporter goal_reporter(goal_handle, [this]() { WaitInterruptibleMs(server_cfg_.feedback_settle_ms); });

    VisionRequestOutcome outcome{};
    if (session_ != nullptr) {
      outcome = session_->ExecuteGoal(seat, goal_reporter);
    } else {
      outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kPolishingFailed);
      outcome.fault_location = "action_server";
      outcome.fault_detail = "vision session unavailable";
      LogError("[Action Error] action={} seat_id={} error_code={} detail={}",
               kRequestRouteActionName,
               seat.seat_id,
               outcome.error_code,
               outcome.fault_detail);
    }

    auto result = std::make_shared<RequestRoute::Result>(ToResultMsg(outcome));
    std::size_t total_json_bytes = 0U;
    for (const auto& route : result->routes) {
      total_json_bytes += route.route_json.size();
    }

    {
      std::lock_guard<std::mutex> lock(goal_mtx_);
      if (!IsWorkerStopping(worker_state_)) {
        worker_state_ = outcome.restart_container ? ActionWorkerState::kFaultLatched : ActionWorkerState::kIdle;
      }
    }

    goal_handle->succeed(result);
    LogInfo("[Action Result] action={} seat_id={} error_code={} routes_cnt={} total_json_bytes={} restart_container={}",
            kRequestRouteActionName,
            seat.seat_id,
            result->error_code,
            result->routes.size(),
            total_json_bytes,
            outcome.restart_container);

    if (outcome.restart_container) {
      LogCritical("gpu fault at {} ({}); shutting down for systemd restart", outcome.fault_location, outcome.fault_detail);
      WaitInterruptibleMs(server_cfg_.feedback_settle_ms);
      if (server_cfg_.shutdown_on_gpu_fault) {
        rclcpp::shutdown();
      }
    }
  }

  std::shared_ptr<VisionSession> session_;
  RequestRouteServerCfg server_cfg_;
  rclcpp_action::Server<RequestRoute>::SharedPtr action_server_;
  mutable std::mutex goal_mtx_;
  std::condition_variable goal_cv_;
  std::shared_ptr<GoalHandle> pending_goal_;
  ActionWorkerState worker_state_{ActionWorkerState::kIdle};
  std::thread worker_thread_;
};

RequestRouteServer::RequestRouteServer(const SteamVisionConfig& cfg)
    : RequestRouteServer(
          BuildSteamVisionSession(cfg),
          RequestRouteServerCfg{cfg.config_dir, cfg.use_logging_stubs, cfg.goal_accept_settle_ms, cfg.feedback_settle_ms, cfg.shutdown_on_gpu_fault}) {}

RequestRouteServer::RequestRouteServer(std::shared_ptr<VisionSession> session,
                                       RequestRouteServerCfg server_cfg)
    : rclcpp::Node("plaif_vision_container"),
      impl_(std::make_shared<RequestRouteServerImpl>(*this, std::move(session), std::move(server_cfg))) {}

RequestRouteServer::~RequestRouteServer() {
  if (impl_ != nullptr) {
    impl_->Shutdown();
  }
}

auto RequestRouteServer::ActionName() const noexcept -> const char* {
  return kRequestRouteActionName;
}

auto RequestRouteServer::RestartRequested() const noexcept -> bool {
  return impl_ != nullptr && impl_->RestartRequested();
}

}
