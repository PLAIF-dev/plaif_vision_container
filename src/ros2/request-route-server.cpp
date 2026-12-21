#include <plaif_logger/logger.h>
#include <plaif_vision_container/request-route-server.h>
#include <plaif_vision_container/route-schema.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <rclcpp/exceptions.hpp>
#include <rclcpp_action/rclcpp_action.hpp>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "convert.h"

namespace plaif_vision_container {

namespace {

inline constexpr std::int64_t kDefaultCancelDeadlineMs = 1000;
inline constexpr std::int64_t kMinCancelDeadlineMs = 1;
inline constexpr std::int64_t kMaxCancelDeadlineMs = 60000;
inline constexpr int kCancelTransitionWaitMs = 50;

enum class ActionWorkerState : std::uint8_t {
  kIdle = 0,
  kExecuting = 1,
  kFaultLatched = 2,
  kStopping = 3,
  kStoppedAfterFault = 4,
};

auto IsWorkerStopping(ActionWorkerState state) noexcept -> bool { return state == ActionWorkerState::kStopping || state == ActionWorkerState::kStoppedAfterFault; }

auto IsFaultLatchedState(ActionWorkerState state) noexcept -> bool { return state == ActionWorkerState::kFaultLatched || state == ActionWorkerState::kStoppedAfterFault; }

auto ClampCancelDeadlineMs(std::int64_t raw_ms) noexcept -> std::int64_t {
  if (raw_ms <= 0) {
    return kDefaultCancelDeadlineMs;
  }
  return std::clamp(raw_ms, kMinCancelDeadlineMs, kMaxCancelDeadlineMs);
}

auto BuildEmptyPhaseResult(const SeatSpec& seat,
                           const std::vector<std::string>& cell_names,
                           std::uint8_t error_code,
                           const char* mode_tag) -> std::shared_ptr<RequestRouteServer::RequestRoute::Result> {
  auto result = std::make_shared<RequestRouteServer::RequestRoute::Result>();
  result->error_code = error_code;
  const auto empty_routes = BuildEmptyCellRoutes(seat, cell_names, mode_tag);
  result->routes.reserve(empty_routes.size());
  for (const auto& route : empty_routes) {
    result->routes.push_back(ToCellRouteMsg(route));
  }
  return result;
}

auto ResolveGoalTerminal(const std::shared_ptr<rclcpp_action::ServerGoalHandle<RequestRouteServer::RequestRoute>>& goal_handle,
                         const std::shared_ptr<RequestRouteServer::RequestRoute::Result>& result,
                         bool client_cancel_requested,
                         bool force_abort) -> void {
  if (goal_handle == nullptr || result == nullptr) {
    return;
  }
  try {
    if (client_cancel_requested) {
      for (int waited = 0; waited < kCancelTransitionWaitMs && !goal_handle->is_canceling(); ++waited) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      }
      if (goal_handle->is_canceling()) {
        goal_handle->canceled(result);
        return;
      }
      goal_handle->abort(result);
      return;
    }
    if (force_abort) {
      goal_handle->abort(result);
      return;
    }
    goal_handle->succeed(result);
  } catch (const rclcpp::exceptions::RCLError& err) {
    LogWarning("[Action Terminal Guard] action={} err={}", kRequestRouteActionName, err.what());
  }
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
    LogInfo("[Action Feedback] action={} seat_id={} step={}/{} stage={} key={} label={} detail={}", kRequestRouteActionName, seat_id, progress.stage_code, progress.total_stages, feedback->stage,
            progress.stage_key, progress.stage_label, progress.stage_detail);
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
    server_cfg_.cancel_deadline_ms = ClampCancelDeadlineMs(server_cfg_.cancel_deadline_ms);
    LogInfo("plaif_vision_container action={} config_dir={} use_logging_stubs={} cancel_deadline_ms={}", kRequestRouteActionName, server_cfg_.config_dir, server_cfg_.use_logging_stubs,
            server_cfg_.cancel_deadline_ms);
    action_server_ = rclcpp_action::create_server<RequestRoute>(node.get_node_base_interface(), node.get_node_clock_interface(), node.get_node_logging_interface(), node.get_node_waitables_interface(),
                                                                kRequestRouteActionName, std::bind(&RequestRouteServerImpl::HandleGoal, this, std::placeholders::_1, std::placeholders::_2),
                                                                std::bind(&RequestRouteServerImpl::HandleCancel, this, std::placeholders::_1),
                                                                std::bind(&RequestRouteServerImpl::HandleAccepted, this, std::placeholders::_1));
    try {
      worker_thread_ = std::thread(&RequestRouteServerImpl::WorkerLoop, this);
      watchdog_thread_ = std::thread(&RequestRouteServerImpl::WatchdogLoop, this);
    } catch (...) {
      Shutdown();
      throw;
    }
    LogInfo("action server ready: {}", kRequestRouteActionName);
  }

  ~RequestRouteServerImpl() { Shutdown(); }

  auto Shutdown() -> void {
    bool fault_latched = false;
    {
      std::lock_guard<std::mutex> lock(goal_mtx_);
      fault_latched = IsFaultLatchedState(worker_state_) || restart_requested_;
      worker_state_ = fault_latched ? ActionWorkerState::kStoppedAfterFault : ActionWorkerState::kStopping;
      if (session_ != nullptr) {
        session_->Cancel();
      }
    }
    goal_cv_.notify_all();
    watchdog_cv_.notify_all();
    if (watchdog_thread_.joinable()) {
      watchdog_thread_.join();
    }
    if (!worker_thread_.joinable()) {
      return;
    }
    if (fault_latched) {
      const std::int64_t wait_ms = std::min(server_cfg_.cancel_deadline_ms, kDefaultCancelDeadlineMs);
      std::unique_lock<std::mutex> lock(goal_mtx_);
      const bool done = goal_cv_.wait_for(lock, std::chrono::milliseconds(wait_ms), [this]() { return worker_done_; });
      lock.unlock();
      if (!done) {
        LogCritical("[Action Shutdown] worker still blocked after {}ms in fault-latched state; detaching for exit", wait_ms);
        worker_thread_.detach();
        return;
      }
    }
    worker_thread_.join();
  }

  auto RestartRequested() const noexcept -> bool {
    std::lock_guard<std::mutex> lock(goal_mtx_);
    return restart_requested_ || IsFaultLatchedState(worker_state_);
  }

 private:
  auto HandleGoal(const rclcpp_action::GoalUUID&,
                  std::shared_ptr<const RequestRoute::Goal> goal) -> rclcpp_action::GoalResponse {
    std::lock_guard<std::mutex> lock(goal_mtx_);
    if (worker_state_ != ActionWorkerState::kIdle || restart_requested_) {
      const char* reason = (IsFaultLatchedState(worker_state_) || restart_requested_) ? "fault_restart_pending" : "busy_or_stopping";
      LogWarning("[Action Goal Rejected] action={} reason={} seat_id={}", kRequestRouteActionName, reason, goal != nullptr ? goal->seat.seat_id : "");
      return rclcpp_action::GoalResponse::REJECT;
    }
    worker_state_ = ActionWorkerState::kExecuting;
    cancel_requested_ = false;
    goal_resolved_ = false;
    if (goal != nullptr) {
      LogInfo("[Action Goal Accepted] action={} seat_id={} model={} drive_type={} side={} material={}", kRequestRouteActionName, goal->seat.seat_id, goal->seat.model, goal->seat.drive_type,
              goal->seat.side, goal->seat.material);
    }
    return rclcpp_action::GoalResponse::ACCEPT_AND_EXECUTE;
  }

  auto HandleCancel(std::shared_ptr<GoalHandle> goal_handle) -> rclcpp_action::CancelResponse {
    std::lock_guard<std::mutex> lock(goal_mtx_);
    const bool has_active = (pending_goal_ != nullptr || active_goal_ != nullptr);
    const bool matches_goal = (goal_handle == nullptr || goal_handle == pending_goal_ || goal_handle == active_goal_);
    if (worker_state_ != ActionWorkerState::kExecuting || goal_resolved_ || !has_active || !matches_goal) {
      LogWarning("[Action Cancel Rejected] action={}", kRequestRouteActionName);
      return rclcpp_action::CancelResponse::REJECT;
    }
    if (!cancel_requested_) {
      cancel_requested_ = true;
      cancel_deadline_at_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(server_cfg_.cancel_deadline_ms);
      if (session_ != nullptr) {
        session_->Cancel();
      }
      LogWarning("[Action Cancel Accepted] action={} deadline_ms={}", kRequestRouteActionName, server_cfg_.cancel_deadline_ms);
    }
    goal_cv_.notify_all();
    watchdog_cv_.notify_all();
    return rclcpp_action::CancelResponse::ACCEPT;
  }

  auto HandleAccepted(std::shared_ptr<GoalHandle> goal_handle) -> void {
    bool resolve_immediately = false;
    {
      std::lock_guard<std::mutex> lock(goal_mtx_);
      if (IsWorkerStopping(worker_state_)) {
        resolve_immediately = true;
      } else {
        pending_goal_ = std::move(goal_handle);
        goal_cv_.notify_one();
      }
    }
    if (resolve_immediately && goal_handle != nullptr) {
      const SeatSpec seat = ToSeatSpec(goal_handle->get_goal()->seat);
      auto result = BuildEmptyPhaseResult(seat, server_cfg_.cell_names, static_cast<std::uint8_t>(VisionAlarmCode::kCanceled), "stopping");
      ResolveGoalTerminal(goal_handle, result, false, true);
    }
  }

  auto WatchdogLoop() -> void {
    for (;;) {
      std::shared_ptr<GoalHandle> expired_goal;
      SeatSpec expired_seat{};
      {
        std::unique_lock<std::mutex> lock(goal_mtx_);
        watchdog_cv_.wait(lock, [this]() { return IsWorkerStopping(worker_state_) || (cancel_requested_ && !goal_resolved_ && (active_goal_ != nullptr || pending_goal_ != nullptr)); });
        if (IsWorkerStopping(worker_state_)) {
          return;
        }
        const auto deadline = cancel_deadline_at_;
        watchdog_cv_.wait_until(lock, deadline, [this]() { return IsWorkerStopping(worker_state_) || goal_resolved_ || !cancel_requested_; });
        if (IsWorkerStopping(worker_state_)) {
          return;
        }
        if (goal_resolved_ || !cancel_requested_) {
          continue;
        }
        if (std::chrono::steady_clock::now() < deadline) {
          continue;
        }
        expired_goal = active_goal_ != nullptr ? active_goal_ : pending_goal_;
        if (expired_goal == nullptr) {
          continue;
        }
        expired_seat = ToSeatSpec(expired_goal->get_goal()->seat);
        goal_resolved_ = true;
        restart_requested_ = true;
        worker_state_ = ActionWorkerState::kFaultLatched;
        active_goal_.reset();
        pending_goal_.reset();
      }
      auto result = BuildEmptyPhaseResult(expired_seat, server_cfg_.cell_names, static_cast<std::uint8_t>(VisionAlarmCode::kCanceled), "cancel_deadline");
      ResolveGoalTerminal(expired_goal, result, true, true);
      LogCritical("[Action Cancel Deadline Latch] seat_id={} fault_latched=true restart_requested=true", expired_seat.seat_id);
      if (server_cfg_.shutdown_on_gpu_fault) {
        rclcpp::shutdown();
      }
    }
  }

  auto MarkWorkerDone() noexcept -> void {
    {
      std::lock_guard<std::mutex> lock(goal_mtx_);
      worker_done_ = true;
    }
    goal_cv_.notify_all();
  }

  auto WorkerLoop() -> void {
    struct DoneGuard final {
      RequestRouteServerImpl* self{nullptr};
      ~DoneGuard() {
        if (self != nullptr) {
          self->MarkWorkerDone();
        }
      }
    } done_guard{this};

    for (;;) {
      std::shared_ptr<GoalHandle> goal_handle;
      bool stopping_drain = false;
      {
        std::unique_lock<std::mutex> lock(goal_mtx_);
        goal_cv_.wait(lock, [this]() { return IsWorkerStopping(worker_state_) || pending_goal_ != nullptr; });
        if (IsWorkerStopping(worker_state_) && pending_goal_ == nullptr) {
          return;
        }
        goal_handle = std::move(pending_goal_);
        active_goal_ = goal_handle;
        stopping_drain = IsWorkerStopping(worker_state_);
      }
      if (stopping_drain) {
        FinalizeStoppingGoal(std::move(goal_handle));
        return;
      }
      ExecuteGoal(std::move(goal_handle));
    }
  }

  auto FinalizeStoppingGoal(std::shared_ptr<GoalHandle> goal_handle) -> void {
    bool should_resolve = false;
    bool client_cancel = false;
    {
      std::lock_guard<std::mutex> lock(goal_mtx_);
      if (!goal_resolved_) {
        goal_resolved_ = true;
        should_resolve = true;
        client_cancel = cancel_requested_;
      }
      active_goal_.reset();
      if (session_ != nullptr && !restart_requested_ && !IsFaultLatchedState(worker_state_)) {
        session_->ClearCancel();
      }
    }
    watchdog_cv_.notify_all();
    if (should_resolve && goal_handle != nullptr) {
      const SeatSpec seat = ToSeatSpec(goal_handle->get_goal()->seat);
      auto result = BuildEmptyPhaseResult(seat, server_cfg_.cell_names, static_cast<std::uint8_t>(VisionAlarmCode::kCanceled), "stopping");
      ResolveGoalTerminal(goal_handle, result, client_cancel, true);
    }
  }

  auto WaitInterruptibleMs(std::int64_t wait_ms) -> void {
    std::unique_lock<std::mutex> lock(goal_mtx_);
    auto predicate = [this]() { return IsWorkerStopping(worker_state_) || cancel_requested_; };
    if (predicate()) {
      return;
    }
    if (wait_ms <= 0) {
      goal_cv_.wait_for(lock, std::chrono::nanoseconds(1), predicate);
      return;
    }
    goal_cv_.wait_for(lock, std::chrono::milliseconds(wait_ms), predicate);
  }

  auto ExecuteGoal(std::shared_ptr<GoalHandle> goal_handle) -> void {
    const auto goal = goal_handle->get_goal();
    const SeatSpec seat = ToSeatSpec(goal->seat);

    WaitInterruptibleMs(server_cfg_.goal_accept_settle_ms);
    GoalFeedbackStageReporter goal_reporter(goal_handle, [this]() { WaitInterruptibleMs(server_cfg_.feedback_settle_ms); });

    VisionRequestOutcome outcome{};
    try {
      if (session_ != nullptr) {
        outcome = session_->ExecuteGoal(seat, goal_reporter);
      } else {
        outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kPolishingFailed);
        outcome.routes = BuildEmptyCellRoutes(seat, server_cfg_.cell_names, "session_unavailable");
        outcome.fault_location = "action_server";
        outcome.fault_detail = "vision session unavailable";
        LogError("[Action Error] action={} seat_id={} error_code={} detail={}", kRequestRouteActionName, seat.seat_id, outcome.error_code, outcome.fault_detail);
      }
    } catch (const std::exception& err) {
      outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kPolishingFailed);
      outcome.routes = BuildEmptyCellRoutes(seat, server_cfg_.cell_names, "exception");
      outcome.restart_container = true;
      outcome.fault_location = "action_server_exception";
      outcome.fault_detail = err.what();
      LogError("[Action Exception] action={} seat_id={} detail={}", kRequestRouteActionName, seat.seat_id, outcome.fault_detail);
    }

    auto result = std::make_shared<RequestRoute::Result>(ToResultMsg(outcome));
    std::size_t total_json_bytes = 0U;
    for (const auto& route : result->routes) {
      total_json_bytes += route.route_json.size();
    }

    bool should_resolve = false;
    bool client_cancel = false;
    bool trigger_shutdown = false;
    {
      std::lock_guard<std::mutex> lock(goal_mtx_);
      if (outcome.restart_container) {
        restart_requested_ = true;
      }
      if (!goal_resolved_) {
        goal_resolved_ = true;
        should_resolve = true;
      }
      client_cancel = cancel_requested_;
      active_goal_.reset();
      const bool fault_latched = restart_requested_ || IsFaultLatchedState(worker_state_);
      if (IsWorkerStopping(worker_state_)) {
        worker_state_ = fault_latched ? ActionWorkerState::kStoppedAfterFault : ActionWorkerState::kStopping;
      } else {
        worker_state_ = fault_latched ? ActionWorkerState::kFaultLatched : ActionWorkerState::kIdle;
      }
      if (session_ != nullptr && !fault_latched) {
        session_->ClearCancel();
      }
      cancel_requested_ = false;
      trigger_shutdown = outcome.restart_container;
    }
    watchdog_cv_.notify_all();

    if (should_resolve) {
      const bool want_canceled = outcome.canceled && client_cancel;
      const bool force_abort = outcome.canceled && !client_cancel;
      ResolveGoalTerminal(goal_handle, result, want_canceled, force_abort);
      LogInfo("[Action Result] action={} seat_id={} canceled={} client_cancel={} error_code={} routes_cnt={} total_json_bytes={} restart_container={}", kRequestRouteActionName, seat.seat_id,
              outcome.canceled, client_cancel, result->error_code, result->routes.size(), total_json_bytes, outcome.restart_container);
    }

    if (trigger_shutdown) {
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
  std::condition_variable watchdog_cv_;
  std::shared_ptr<GoalHandle> pending_goal_;
  std::shared_ptr<GoalHandle> active_goal_;
  ActionWorkerState worker_state_{ActionWorkerState::kIdle};
  bool cancel_requested_{false};
  bool goal_resolved_{false};
  bool restart_requested_{false};
  bool worker_done_{false};
  std::chrono::steady_clock::time_point cancel_deadline_at_{};
  std::thread worker_thread_;
  std::thread watchdog_thread_;
};

RequestRouteServer::RequestRouteServer(const SteamVisionConfig& cfg)
    : RequestRouteServer(BuildSteamVisionSession(cfg),
                         RequestRouteServerCfg{
                             cfg.config_dir,
                             cfg.use_logging_stubs,
                             cfg.goal_accept_settle_ms,
                             cfg.feedback_settle_ms,
                             cfg.shutdown_on_gpu_fault,
                             cfg.cancel_deadline_ms,
                             cfg.cell_names,
                         }) {}

RequestRouteServer::RequestRouteServer(std::shared_ptr<VisionSession> session,
                                       RequestRouteServerCfg server_cfg)
    : rclcpp::Node("plaif_vision_container"),
      impl_(std::make_shared<RequestRouteServerImpl>(*this,
                                                     std::move(session),
                                                     std::move(server_cfg))) {}

RequestRouteServer::~RequestRouteServer() {
  if (impl_ != nullptr) {
    impl_->Shutdown();
  }
}

auto RequestRouteServer::ActionName() const noexcept -> const char* { return kRequestRouteActionName; }

auto RequestRouteServer::RestartRequested() const noexcept -> bool { return impl_ != nullptr && impl_->RestartRequested(); }

}
