#include <plaif_logger/logger.h>
#include <plaif_vision_container/request-route-server.h>

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <rclcpp_action/rclcpp_action.hpp>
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

auto IsWorkerStopping(ActionWorkerState state) noexcept -> bool { return state == ActionWorkerState::kStopping || state == ActionWorkerState::kStoppedAfterFault; }

auto IsFaultLatchedState(ActionWorkerState state) noexcept -> bool { return state == ActionWorkerState::kFaultLatched || state == ActionWorkerState::kStoppedAfterFault; }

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
    if (rclcpp::ok()) {
      try {
        goal_handle_->publish_feedback(feedback);
      } catch (const std::exception& err) {
        LogWarning("[Action Feedback Error] action={} seat_id={} detail={}", kRequestRouteActionName, seat_id, err.what());
      }
    }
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
    LogInfo("plaif_vision_container action={} config_dir={} use_logging_stubs={} cancel_deadline_ms={}", kRequestRouteActionName, server_cfg_.config_dir, server_cfg_.use_logging_stubs,
            server_cfg_.cancel_deadline_ms);
    action_server_ = rclcpp_action::create_server<RequestRoute>(node.get_node_base_interface(), node.get_node_clock_interface(), node.get_node_logging_interface(), node.get_node_waitables_interface(),
                                                                kRequestRouteActionName, std::bind(&RequestRouteServerImpl::HandleGoal, this, std::placeholders::_1, std::placeholders::_2),
                                                                std::bind(&RequestRouteServerImpl::HandleCancel, this, std::placeholders::_1),
                                                                std::bind(&RequestRouteServerImpl::HandleAccepted, this, std::placeholders::_1));
    worker_thread_ = std::thread(&RequestRouteServerImpl::WorkerLoop, this);
    LogInfo("action server ready: {}", kRequestRouteActionName);
  }

  ~RequestRouteServerImpl() { Shutdown(); }

  auto Shutdown() -> void {
    {
      std::lock_guard<std::mutex> lock(goal_mtx_);
      worker_state_ = IsFaultLatchedState(worker_state_) ? ActionWorkerState::kStoppedAfterFault : ActionWorkerState::kStopping;
      cancel_requested_ = true;
    }
    if (session_ != nullptr) {
      session_->RequestCancel();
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
      LogWarning("[Action Goal Rejected] action={} reason={} seat_id={}", kRequestRouteActionName, reason, goal != nullptr ? goal->seat.seat_id : "");
      return rclcpp_action::GoalResponse::REJECT;
    }
    worker_state_ = ActionWorkerState::kExecuting;
    cancel_requested_ = false;
    cancel_requested_at_ = {};
    if (session_ != nullptr) {
      session_->ClearCancel();
    }
    if (goal != nullptr) {
      LogInfo("[Action Goal Accepted] action={} seat_id={} model={} drive_type={} side={} material={}", kRequestRouteActionName, goal->seat.seat_id, goal->seat.model, goal->seat.drive_type,
              goal->seat.side, goal->seat.material);
    }
    return rclcpp_action::GoalResponse::ACCEPT_AND_EXECUTE;
  }

  auto HandleCancel(std::shared_ptr<GoalHandle> goal_handle) -> rclcpp_action::CancelResponse {
    bool matches = false;
    {
      std::lock_guard<std::mutex> lock(goal_mtx_);
      if (goal_handle != nullptr && (goal_handle == active_goal_ || goal_handle == pending_goal_)) {
        matches = true;
        if (!cancel_requested_) {
          cancel_requested_ = true;
          cancel_requested_at_ = std::chrono::steady_clock::now();
        }
      }
    }
    if (!matches) {
      LogWarning("[Action Cancel Rejected] action={} reason=no_matching_active_goal", kRequestRouteActionName);
      return rclcpp_action::CancelResponse::REJECT;
    }
    if (session_ != nullptr) {
      session_->RequestCancel();
    }
    goal_cv_.notify_all();
    LogWarning("[Action Cancel Accepted] action={} deadline_ms={}", kRequestRouteActionName, server_cfg_.cancel_deadline_ms);
    return rclcpp_action::CancelResponse::ACCEPT;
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
        active_goal_ = goal_handle;
      }
      ExecuteGoal(std::move(goal_handle));
    }
  }

  auto IsCancelOrStoppingLocked() const noexcept -> bool { return IsWorkerStopping(worker_state_) || cancel_requested_; }

  auto WaitInterruptibleMs(std::int64_t wait_ms) -> void {
    std::unique_lock<std::mutex> lock(goal_mtx_);
    if (IsCancelOrStoppingLocked()) {
      return;
    }
    if (wait_ms <= 0) {
      goal_cv_.wait_for(lock, std::chrono::nanoseconds(1), [this]() { return IsCancelOrStoppingLocked(); });
      return;
    }
    goal_cv_.wait_for(lock, std::chrono::milliseconds(wait_ms), [this]() { return IsCancelOrStoppingLocked(); });
  }

  auto IsCancelSignaled(const std::shared_ptr<GoalHandle>& goal_handle) const -> bool {
    std::lock_guard<std::mutex> lock(goal_mtx_);
    return cancel_requested_ || (goal_handle != nullptr && goal_handle->is_canceling());
  }

  auto LogCancelLatencyIfRequested() const -> void {
    std::chrono::steady_clock::time_point requested_at{};
    {
      std::lock_guard<std::mutex> lock(goal_mtx_);
      if (!cancel_requested_ || cancel_requested_at_ == std::chrono::steady_clock::time_point{}) {
        return;
      }
      requested_at = cancel_requested_at_;
    }
    const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - requested_at).count();
    if (server_cfg_.cancel_deadline_ms > 0 && elapsed_ms > server_cfg_.cancel_deadline_ms) {
      LogError("[Action Cancel Deadline Exceeded] action={} elapsed_ms={} deadline_ms={}", kRequestRouteActionName, elapsed_ms, server_cfg_.cancel_deadline_ms);
    } else {
      LogInfo("[Action Cancel Settled] action={} elapsed_ms={} deadline_ms={}", kRequestRouteActionName, elapsed_ms, server_cfg_.cancel_deadline_ms);
    }
  }

  auto PublishTerminalResult(const std::shared_ptr<GoalHandle>& goal_handle,
                             const std::shared_ptr<RequestRoute::Result>& result,
                             bool finish_canceled) -> void {
    if (!rclcpp::ok() || goal_handle == nullptr) {
      return;
    }
    try {
      if (finish_canceled && goal_handle->is_canceling()) {
        goal_handle->canceled(result);
      } else {
        goal_handle->succeed(result);
      }
    } catch (const std::exception& err) {
      LogWarning("[Action Result Publish Error] action={} detail={}", kRequestRouteActionName, err.what());
    }
  }

  auto ExecuteGoal(std::shared_ptr<GoalHandle> goal_handle) -> void {
    const auto goal = goal_handle->get_goal();
    const SeatSpec seat = ToSeatSpec(goal->seat);

    WaitInterruptibleMs(server_cfg_.goal_accept_settle_ms);
    VisionRequestOutcome outcome{};

    try {
      if (IsCancelSignaled(goal_handle)) {
        outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kCancelled);
        outcome.cancelled = true;
        outcome.fault_location = "action_server";
        outcome.fault_detail = "cancelled before execution";
      } else {
        GoalFeedbackStageReporter goal_reporter(goal_handle, [this]() { WaitInterruptibleMs(server_cfg_.feedback_settle_ms); });
        if (session_ != nullptr) {
          outcome = session_->ExecuteGoal(seat, goal_reporter);
        } else {
          outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kPolishingFailed);
          outcome.fault_location = "action_server";
          outcome.fault_detail = "vision session unavailable";
          LogError("[Action Error] action={} seat_id={} error_code={} detail={}", kRequestRouteActionName, seat.seat_id, outcome.error_code, outcome.fault_detail);
        }
      }
    } catch (const std::exception& err) {
      outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kPolishingFailed);
      outcome.cancelled = false;
      outcome.restart_container = false;
      outcome.fault_location = "action_server";
      outcome.fault_detail = err.what();
      LogError("[Action Worker Exception] action={} seat_id={} detail={}", kRequestRouteActionName, seat.seat_id, err.what());
    }

    auto result = std::make_shared<RequestRoute::Result>(ToResultMsg(outcome));
    std::size_t total_json_bytes = 0U;
    for (const auto& route : result->routes) {
      total_json_bytes += route.route_json.size();
    }

    const bool finish_canceled = !outcome.restart_container && outcome.cancelled;
    LogCancelLatencyIfRequested();

    {
      std::lock_guard<std::mutex> lock(goal_mtx_);
      active_goal_.reset();
      cancel_requested_ = false;
      cancel_requested_at_ = {};
      if (!IsWorkerStopping(worker_state_)) {
        worker_state_ = outcome.restart_container ? ActionWorkerState::kFaultLatched : ActionWorkerState::kIdle;
      }
    }

    PublishTerminalResult(goal_handle, result, finish_canceled);

    if (finish_canceled) {
      LogWarning("[Action Canceled] action={} seat_id={} error_code={} location={}", kRequestRouteActionName, seat.seat_id, result->error_code, outcome.fault_location);
      return;
    }

    LogInfo("[Action Result] action={} seat_id={} error_code={} routes_cnt={} total_json_bytes={} restart_container={}", kRequestRouteActionName, seat.seat_id, result->error_code,
            result->routes.size(), total_json_bytes, outcome.restart_container);

    if (outcome.restart_container) {
      LogCritical("gpu fault at {} ({}); shutting down for systemd restart", outcome.fault_location, outcome.fault_detail);
      WaitInterruptibleMs(server_cfg_.feedback_settle_ms);
      if (server_cfg_.shutdown_on_gpu_fault && rclcpp::ok()) {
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
  std::shared_ptr<GoalHandle> active_goal_;
  bool cancel_requested_{false};
  std::chrono::steady_clock::time_point cancel_requested_at_{};
  ActionWorkerState worker_state_{ActionWorkerState::kIdle};
  std::thread worker_thread_;
};

auto DeclareAndLoadSteamVisionConfig(rclcpp::Node& node,
                                     const std::string& default_config_dir) -> SteamVisionConfig {
  SteamVisionConfig cfg{};
  const std::string raw_config_dir = node.declare_parameter<std::string>("config_dir", default_config_dir);
  cfg.config_dir = raw_config_dir.empty() ? default_config_dir : raw_config_dir;
  cfg.use_logging_stubs = node.declare_parameter<bool>("use_logging_stubs", true);

  const std::int64_t raw_w = node.declare_parameter<std::int64_t>("frame_width", 2448);
  if (raw_w <= 0) {
    LogWarning("invalid frame_width={}; falling back to default 2448", raw_w);
    cfg.session.frame_width = 2448;
  } else {
    cfg.session.frame_width = static_cast<int>(raw_w);
  }

  const std::int64_t raw_h = node.declare_parameter<std::int64_t>("frame_height", 2048);
  if (raw_h <= 0) {
    LogWarning("invalid frame_height={}; falling back to default 2048", raw_h);
    cfg.session.frame_height = 2048;
  } else {
    cfg.session.frame_height = static_cast<int>(raw_h);
  }

  const std::string default_settings = cfg.config_dir.empty() ? "" : (cfg.config_dir + "/camera/2_plus_lr110.yml");
  const std::string raw_settings = node.declare_parameter<std::string>("settings_yml_path", default_settings);
  cfg.session.settings_yml_path = raw_settings.empty() ? default_settings : raw_settings;
  cfg.camera.default_settings_yml = cfg.session.settings_yml_path;
  cfg.camera.expected_width = cfg.session.frame_width;
  cfg.camera.expected_height = cfg.session.frame_height;

  cfg.artifact_dir = node.declare_parameter<std::string>("artifact_dir", "");

  const std::int64_t raw_ret = node.declare_parameter<std::int64_t>("artifact_retention_days", 180);
  if (raw_ret < 0 || raw_ret > 3650) {
    LogWarning("invalid artifact_retention_days={}; falling back to default 180", raw_ret);
    cfg.artifact_retention_days = 180;
  } else {
    cfg.artifact_retention_days = static_cast<int>(raw_ret);
  }

  const std::int64_t raw_accept_ms = node.declare_parameter<std::int64_t>("goal_accept_settle_ms", 10);
  if (raw_accept_ms < 0) {
    LogWarning("invalid goal_accept_settle_ms={}; falling back to default 10", raw_accept_ms);
    cfg.goal_accept_settle_ms = 10;
  } else {
    cfg.goal_accept_settle_ms = raw_accept_ms;
  }

  const std::int64_t raw_fb_ms = node.declare_parameter<std::int64_t>("feedback_settle_ms", 10);
  if (raw_fb_ms < 0) {
    LogWarning("invalid feedback_settle_ms={}; falling back to default 10", raw_fb_ms);
    cfg.feedback_settle_ms = 10;
  } else {
    cfg.feedback_settle_ms = raw_fb_ms;
  }

  const std::int64_t raw_cancel_ms = node.declare_parameter<std::int64_t>("cancel_deadline_ms", kDefaultCancelDeadlineMs);
  if (raw_cancel_ms <= 0) {
    LogWarning("invalid cancel_deadline_ms={}; falling back to default {}", raw_cancel_ms, kDefaultCancelDeadlineMs);
    cfg.cancel_deadline_ms = kDefaultCancelDeadlineMs;
  } else {
    cfg.cancel_deadline_ms = raw_cancel_ms;
  }

  const std::int64_t raw_max_bytes = node.declare_parameter<std::int64_t>("max_route_bytes", static_cast<std::int64_t>(kDefaultMaxRouteBytes));
  if (raw_max_bytes <= 0 || static_cast<std::size_t>(raw_max_bytes) > kDefaultMaxRouteBytes) {
    LogWarning("invalid max_route_bytes={}; falling back to cap {}", raw_max_bytes, kDefaultMaxRouteBytes);
    cfg.max_route_bytes = kDefaultMaxRouteBytes;
  } else {
    cfg.max_route_bytes = static_cast<std::size_t>(raw_max_bytes);
  }

  const double raw_cov = node.declare_parameter<double>("preliminary_coverage_threshold", 0.005);
  if (raw_cov < 0.0 || raw_cov > 1.0) {
    LogWarning("invalid preliminary_coverage_threshold={}; falling back to default 0.005", raw_cov);
    cfg.preliminary_coverage_threshold = 0.005;
  } else {
    cfg.preliminary_coverage_threshold = raw_cov;
  }

  const double raw_step = node.declare_parameter<double>("scanline_step_px", 16.0);
  if (raw_step < 1.0) {
    LogWarning("invalid scanline_step_px={}; falling back to default 16.0", raw_step);
    cfg.scanline_step_px = 16.0;
  } else {
    cfg.scanline_step_px = raw_step;
  }

  cfg.shutdown_on_gpu_fault = node.declare_parameter<bool>("shutdown_on_gpu_fault", true);

  cfg.model_runtime_root = node.declare_parameter<std::string>("model_runtime_root", "");
  cfg.model_family = node.declare_parameter<std::string>("model_family", "");
  cfg.model_task = node.declare_parameter<std::string>("model_task", "");
  cfg.model_bundle = node.declare_parameter<std::string>("model_bundle", "");

  cfg.session.max_route_bytes = cfg.max_route_bytes;
  cfg.session.cancel_deadline_ms = cfg.cancel_deadline_ms;
  return cfg;
}

RequestRouteServer::RequestRouteServer(const SteamVisionConfig& cfg)
    : RequestRouteServer(BuildSteamVisionSession(cfg),
                         RequestRouteServerCfg{
                             cfg.config_dir,
                             cfg.use_logging_stubs,
                             cfg.goal_accept_settle_ms,
                             cfg.feedback_settle_ms,
                             cfg.shutdown_on_gpu_fault,
                             cfg.cancel_deadline_ms,
                         }) {}

RequestRouteServer::RequestRouteServer(const std::string& default_config_dir,
                                       const rclcpp::NodeOptions& options)
    : rclcpp::Node("plaif_vision_container",
                   options) {
  const auto cfg = DeclareAndLoadSteamVisionConfig(*this, default_config_dir);
  auto session = BuildSteamVisionSession(cfg);
  RequestRouteServerCfg server_cfg{
      cfg.config_dir, cfg.use_logging_stubs, cfg.goal_accept_settle_ms, cfg.feedback_settle_ms, cfg.shutdown_on_gpu_fault, cfg.cancel_deadline_ms,
  };
  impl_ = std::make_shared<RequestRouteServerImpl>(*this, std::move(session), std::move(server_cfg));
}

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
