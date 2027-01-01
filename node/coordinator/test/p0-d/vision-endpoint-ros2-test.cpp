#include "vision-endpoint/vision-endpoint-ros2.h"

#include <gtest/gtest.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <plaif_steam_msgs/action/request_route.hpp>
#include <rclcpp/rclcpp.hpp>
#include <rclcpp_action/rclcpp_action.hpp>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "vision-controller.h"

namespace vision::ros2 {
namespace {

using RequestRouteAction = plaif_steam_msgs::action::RequestRoute;
using RouteClient        = rclcpp_action::Client<RequestRouteAction>;
using RouteGoalHandle    = RouteClient::GoalHandle;
using CancelRespCode     = RouteClient::CancelResponse;

constexpr auto kWaitTimeout  = std::chrono::milliseconds(3000);
constexpr auto kShortTimeout = std::chrono::milliseconds(500);
constexpr auto kHoldWindow   = std::chrono::milliseconds(20);

std::atomic<std::uint64_t> g_ns_seq{0u};

template <typename T>
class Waitable final {
 public:
  auto Set(T val) -> void {
    {
      std::lock_guard<std::mutex> lock(mtx_);
      val_.emplace(std::move(val));
    }
    cv_.notify_all();
  }

  auto Wait(std::chrono::milliseconds timeout = kWaitTimeout) -> std::optional<T> {
    std::unique_lock<std::mutex> lock(mtx_);
    if (!cv_.wait_for(lock, timeout, [this]() { return val_.has_value(); })) {
      return std::nullopt;
    }
    return val_;
  }

  auto IsSet() const -> bool {
    std::lock_guard<std::mutex> lock(mtx_);
    return val_.has_value();
  }

 private:
  mutable std::mutex      mtx_;
  std::condition_variable cv_;
  std::optional<T>        val_;
};

struct GoalTracker final {
  Waitable<RouteGoalHandle::SharedPtr> goal_resp;
  Waitable<RouteClient::WrappedResult> result;

  mutable std::mutex        fb_mtx;
  std::condition_variable   fb_cv;
  std::vector<std::uint8_t> stages;

  auto RecordStage(std::uint8_t stage) -> void {
    {
      std::lock_guard<std::mutex> lock(fb_mtx);
      stages.push_back(stage);
    }
    fb_cv.notify_all();
  }

  auto WaitFeedbackCount(std::size_t               expected_cnt,
                         std::chrono::milliseconds timeout = kWaitTimeout) -> bool {
    std::unique_lock<std::mutex> lock(fb_mtx);
    return fb_cv.wait_for(lock, timeout, [this, expected_cnt]() {
      return stages.size() >= expected_cnt;
    });
  }

  auto Stages() const -> std::vector<std::uint8_t> {
    std::lock_guard<std::mutex> lock(fb_mtx);
    return stages;
  }
};

struct AcceptedGoalRecord final {
  GoalId   goal_id{0u};
  SeatInfo seat;
};

enum class CtrlState : std::uint8_t {
  kUninitialized = 0,
  kIdle          = 1,
  kReserved      = 2,
  kRunning       = 3,
};

class FakeControllerState final {
 public:
  auto SetInitResult(bool ok) -> void {
    std::lock_guard<std::mutex> lock(mtx_);
    init_res_ = ok;
  }

  auto SetBlockInit(bool block) -> void {
    std::lock_guard<std::mutex> lock(mtx_);
    block_init_        = block;
    init_entered_      = false;
    allow_init_finish_ = false;
  }

  auto WaitForInitEntered(std::chrono::milliseconds timeout = kWaitTimeout) -> bool {
    std::unique_lock<std::mutex> lock(mtx_);
    return cv_.wait_for(lock, timeout, [this]() { return init_entered_; });
  }

  auto AllowInitFinish() -> void {
    {
      std::lock_guard<std::mutex> lock(mtx_);
      allow_init_finish_ = true;
    }
    cv_.notify_all();
  }

  auto SetBlockDeinit(bool block) -> void {
    std::lock_guard<std::mutex> lock(mtx_);
    block_deinit_        = block;
    deinit_entered_      = false;
    allow_deinit_finish_ = false;
  }

  auto WaitForDeinitEntered(std::chrono::milliseconds timeout = kWaitTimeout) -> bool {
    std::unique_lock<std::mutex> lock(mtx_);
    return cv_.wait_for(lock, timeout, [this]() { return deinit_entered_; });
  }

  auto AllowDeinitFinish() -> void {
    {
      std::lock_guard<std::mutex> lock(mtx_);
      allow_deinit_finish_ = true;
    }
    cv_.notify_all();
  }

  auto SetTryAcceptResult(bool accept) -> void {
    std::lock_guard<std::mutex> lock(mtx_);
    try_accept_res_ = accept;
  }

  auto SetCancelBehavior(bool        ret,
                         bool        block,
                         bool        inline_complete,
                         RouteResult inline_res = RouteResult{ActionResult::kCanceled, 0u, {}}) -> void {
    std::lock_guard<std::mutex> lock(mtx_);
    cancel_res_                = ret;
    block_cancel_              = block;
    cancel_entered_            = false;
    allow_cancel_finish_       = false;
    inline_complete_on_cancel_ = inline_complete;
    inline_cancel_res_         = std::move(inline_res);
  }

  auto WaitForCancelEntered(std::chrono::milliseconds timeout = kWaitTimeout) -> bool {
    std::unique_lock<std::mutex> lock(mtx_);
    return cv_.wait_for(lock, timeout, [this]() { return cancel_entered_; });
  }

  auto AllowCancelFinish() -> void {
    {
      std::lock_guard<std::mutex> lock(mtx_);
      allow_cancel_finish_ = true;
    }
    cv_.notify_all();
  }

  auto SetDtorProbe(std::function<void()> probe) -> void {
    std::lock_guard<std::mutex> lock(mtx_);
    dtor_probe_ = std::move(probe);
  }

  auto WaitForStartCalls(std::size_t               expected_cnt,
                         std::chrono::milliseconds timeout = kWaitTimeout) -> bool {
    std::unique_lock<std::mutex> lock(mtx_);
    return cv_.wait_for(lock, timeout, [this, expected_cnt]() {
      return start_calls_ >= expected_cnt;
    });
  }

  auto EmitFeedback(Stage stage) -> void {
    IVisionController::FeedbackCallback cb;
    {
      std::lock_guard<std::mutex> lock(mtx_);
      cb = on_feedback_;
    }
    if (cb) {
      cb(stage);
    }
  }

  auto Complete(const RouteResult& res) -> void {
    IVisionController::CompletionCallback cb;
    {
      std::lock_guard<std::mutex> lock(mtx_);
      // Contract C1: clear busy state before invoking on_complete.
      if (state_ == CtrlState::kRunning || state_ == CtrlState::kReserved) {
        state_ = CtrlState::kIdle;
      }
      reserved_goal_.reset();
      active_goal_.reset();
      on_feedback_ = nullptr;
      cb           = std::move(on_complete_);
    }
    if (cb) {
      cb(res);
    }
  }

  auto OnInitialize() -> bool {
    bool should_block = false;
    {
      std::lock_guard<std::mutex> lock(mtx_);
      ++init_calls_;
      should_block = block_init_;
      if (should_block) {
        init_entered_ = true;
      }
    }
    if (should_block) {
      cv_.notify_all();
      std::unique_lock<std::mutex> lock(mtx_);
      cv_.wait(lock, [this]() { return allow_init_finish_; });
    }
    bool ok = false;
    {
      std::lock_guard<std::mutex> lock(mtx_);
      ok = init_res_;
      if (ok) {
        state_ = CtrlState::kIdle;
      }
    }
    cv_.notify_all();
    return ok;
  }

  auto OnDeinitialize() -> void {
    bool should_block = false;
    {
      std::lock_guard<std::mutex> lock(mtx_);
      ++deinit_calls_;
      events_.push_back("deinit");
      // Contract C2: drop pending reservation and running goal.
      state_ = CtrlState::kUninitialized;
      reserved_goal_.reset();
      active_goal_.reset();
      on_feedback_ = nullptr;
      on_complete_ = nullptr;
      should_block = block_deinit_;
      if (should_block) {
        deinit_entered_ = true;
      }
    }
    cv_.notify_all();
    if (should_block) {
      std::unique_lock<std::mutex> lock(mtx_);
      cv_.wait(lock, [this]() { return allow_deinit_finish_; });
    }
  }

  auto OnTryAcceptGoal(GoalId          goal_id,
                       const SeatInfo& seat) -> bool {
    std::lock_guard<std::mutex> lock(mtx_);
    ++try_accept_calls_;
    if (!try_accept_res_ || state_ != CtrlState::kIdle) {
      return false;
    }
    state_         = CtrlState::kReserved;
    reserved_goal_ = goal_id;
    accepted_.push_back(AcceptedGoalRecord{goal_id, seat});
    cv_.notify_all();
    return true;
  }

  auto OnStartGoal(GoalId                                goal_id,
                   IVisionController::FeedbackCallback   on_feedback,
                   IVisionController::CompletionCallback on_complete) -> void {
    std::lock_guard<std::mutex> lock(mtx_);
    ++start_calls_;
    started_goal_ids_.push_back(goal_id);
    if (state_ == CtrlState::kReserved && reserved_goal_ == goal_id) {
      state_       = CtrlState::kRunning;
      active_goal_ = goal_id;
      reserved_goal_.reset();
      on_feedback_ = std::move(on_feedback);
      on_complete_ = std::move(on_complete);
    }
    cv_.notify_all();
  }

  auto OnCancelGoal(GoalId goal_id) -> bool {
    bool                                  ret          = false;
    bool                                  should_block = false;
    IVisionController::CompletionCallback inline_cb;
    RouteResult                           inline_res;
    {
      std::lock_guard<std::mutex> lock(mtx_);
      ++cancel_calls_;
      canceled_goal_ids_.push_back(goal_id);
      ret          = cancel_res_;
      should_block = block_cancel_;
      if (should_block) {
        cancel_entered_ = true;
      }
      if (inline_complete_on_cancel_ && state_ == CtrlState::kRunning && active_goal_ == goal_id) {
        state_ = CtrlState::kIdle;
        active_goal_.reset();
        reserved_goal_.reset();
        on_feedback_ = nullptr;
        inline_cb    = std::move(on_complete_);
        inline_res   = inline_cancel_res_;
      }
    }
    if (should_block) {
      cv_.notify_all();
      std::unique_lock<std::mutex> lock(mtx_);
      cv_.wait(lock, [this]() { return allow_cancel_finish_; });
    }
    if (inline_cb) {
      inline_cb(inline_res);
    }
    cv_.notify_all();
    return ret;
  }

  auto OnDestroy() -> void {
    std::function<void()> probe;
    {
      std::lock_guard<std::mutex> lock(mtx_);
      probe = std::move(dtor_probe_);
    }
    if (probe) {
      probe();
    }
    {
      std::lock_guard<std::mutex> lock(mtx_);
      destroyed_ = true;
      events_.push_back("ctrl_dtor");
    }
    cv_.notify_all();
  }

  auto InitCalls() const -> std::size_t {
    std::lock_guard<std::mutex> lock(mtx_);
    return init_calls_;
  }

  auto DeinitCalls() const -> std::size_t {
    std::lock_guard<std::mutex> lock(mtx_);
    return deinit_calls_;
  }

  auto TryAcceptCalls() const -> std::size_t {
    std::lock_guard<std::mutex> lock(mtx_);
    return try_accept_calls_;
  }

  auto StartCalls() const -> std::size_t {
    std::lock_guard<std::mutex> lock(mtx_);
    return start_calls_;
  }

  auto CancelCalls() const -> std::size_t {
    std::lock_guard<std::mutex> lock(mtx_);
    return cancel_calls_;
  }

  auto IsDestroyed() const -> bool {
    std::lock_guard<std::mutex> lock(mtx_);
    return destroyed_;
  }

  auto AcceptedRecords() const -> std::vector<AcceptedGoalRecord> {
    std::lock_guard<std::mutex> lock(mtx_);
    return accepted_;
  }

  auto StartedGoalIds() const -> std::vector<GoalId> {
    std::lock_guard<std::mutex> lock(mtx_);
    return started_goal_ids_;
  }

  auto CanceledGoalIds() const -> std::vector<GoalId> {
    std::lock_guard<std::mutex> lock(mtx_);
    return canceled_goal_ids_;
  }

  auto Events() const -> std::vector<std::string> {
    std::lock_guard<std::mutex> lock(mtx_);
    return events_;
  }

 private:
  mutable std::mutex      mtx_;
  std::condition_variable cv_;

  CtrlState             state_{CtrlState::kUninitialized};
  std::optional<GoalId> reserved_goal_;
  std::optional<GoalId> active_goal_;

  bool init_res_{true};
  bool block_init_{false};
  bool init_entered_{false};
  bool allow_init_finish_{false};

  bool block_deinit_{false};
  bool deinit_entered_{false};
  bool allow_deinit_finish_{false};

  bool        try_accept_res_{true};
  bool        cancel_res_{true};
  bool        block_cancel_{false};
  bool        cancel_entered_{false};
  bool        allow_cancel_finish_{false};
  bool        inline_complete_on_cancel_{false};
  RouteResult inline_cancel_res_{ActionResult::kCanceled, 0u, {}};

  IVisionController::FeedbackCallback   on_feedback_;
  IVisionController::CompletionCallback on_complete_;
  std::function<void()>                 dtor_probe_;

  std::size_t                     init_calls_{0u};
  std::size_t                     deinit_calls_{0u};
  std::size_t                     try_accept_calls_{0u};
  std::size_t                     start_calls_{0u};
  std::size_t                     cancel_calls_{0u};
  bool                            destroyed_{false};
  std::vector<AcceptedGoalRecord> accepted_;
  std::vector<GoalId>             started_goal_ids_;
  std::vector<GoalId>             canceled_goal_ids_;
  std::vector<std::string>        events_;
};

class FakeVisionController final : public IVisionController {
 public:
  explicit FakeVisionController(std::shared_ptr<FakeControllerState> state)
      : state_(std::move(state)) {}

  ~FakeVisionController() override {
    if (state_ != nullptr) {
      state_->OnDestroy();
    }
  }

  FakeVisionController(const FakeVisionController&)                    = delete;
  auto operator=(const FakeVisionController&) -> FakeVisionController& = delete;
  FakeVisionController(FakeVisionController&&)                         = delete;
  auto operator=(FakeVisionController&&) -> FakeVisionController&      = delete;

  auto Initialize() -> bool override { return state_->OnInitialize(); }

  auto Deinitialize() -> void override { state_->OnDeinitialize(); }

  auto TryAcceptGoal(GoalId          goal_id,
                     const SeatInfo& seat) -> bool override {
    return state_->OnTryAcceptGoal(goal_id, seat);
  }

  auto StartGoal(GoalId             goal_id,
                 FeedbackCallback   on_feedback,
                 CompletionCallback on_complete) -> void override {
    state_->OnStartGoal(goal_id, std::move(on_feedback), std::move(on_complete));
  }

  auto CancelGoal(GoalId goal_id) -> bool override { return state_->OnCancelGoal(goal_id); }

 private:
  std::shared_ptr<FakeControllerState> state_;
};

auto MakeGoalMsg(const std::string& seat_id,
                 std::uint8_t       model,
                 std::uint8_t       drive_type,
                 std::uint8_t       side,
                 std::uint8_t       material) -> RequestRouteAction::Goal {
  RequestRouteAction::Goal goal;
  goal.seat.seat_id    = seat_id;
  goal.seat.model      = model;
  goal.seat.drive_type = drive_type;
  goal.seat.side       = side;
  goal.seat.material   = material;
  return goal;
}

class VisionEndpointRos2Test : public ::testing::Test {
 protected:
  auto SetUp() -> void override {
    ::setenv("ROS_AUTOMATIC_DISCOVERY_RANGE", "LOCALHOST", 1);

    const std::size_t domain_id = 200u + (static_cast<std::size_t>(::getpid()) % 30u);
    const auto        seq       = g_ns_seq.fetch_add(1u, std::memory_order_relaxed);
    ns_                         = "/vision_ep_test_" + std::to_string(::getpid()) + "_" + std::to_string(seq);

    ctx_ = std::make_shared<rclcpp::Context>();
    rclcpp::InitOptions init_opts;
    init_opts.set_domain_id(domain_id);
    ctx_->init(0, nullptr, init_opts);

    rclcpp::NodeOptions node_opts;
    node_opts.context(ctx_);
    server_node_     = std::make_shared<rclcpp::Node>("vision_ep_server_node", ns_, node_opts);
    client_node_     = std::make_shared<rclcpp::Node>("vision_ep_client_node", ns_, node_opts);
    client_cb_group_ = client_node_->create_callback_group(rclcpp::CallbackGroupType::Reentrant);
    client_          = rclcpp_action::create_client<RequestRouteAction>(client_node_,
                                                                        "camera/request_route",
                                                                        client_cb_group_);

    rclcpp::ExecutorOptions exec_opts;
    exec_opts.context = ctx_;
    exec_             = std::make_shared<rclcpp::executors::MultiThreadedExecutor>(exec_opts, 4u);
    exec_->add_node(client_node_);
  }

  auto TearDown() -> void override {
    endpoint_.reset();
    client_.reset();
    if (exec_ != nullptr) {
      exec_->cancel();
    }
    if (ctx_ != nullptr && ctx_->is_valid()) {
      ctx_->shutdown("test complete");
    }
    if (spin_thread_.joinable()) {
      spin_thread_.join();
    }
    exec_.reset();
    client_cb_group_.reset();
    client_node_.reset();
    server_node_.reset();
    ctx_.reset();
  }

  auto CreateEndpointAndSpin(std::unique_ptr<IVisionController> ctrl) -> bool {
    endpoint_ = std::make_unique<VisionEndpointRos2>(*server_node_, "", std::move(ctrl));
    exec_->add_node(server_node_);
    spin_thread_ = std::thread([this]() { exec_->spin(); });
    return client_->wait_for_action_server(kWaitTimeout);
  }

  auto SendGoal(const RequestRouteAction::Goal& goal) -> std::shared_ptr<GoalTracker> {
    auto                         tracker = std::make_shared<GoalTracker>();
    RouteClient::SendGoalOptions opts;
    opts.goal_response_callback = [tracker](const RouteGoalHandle::SharedPtr& gh) {
      tracker->goal_resp.Set(gh);
    };
    opts.feedback_callback = [tracker](RouteGoalHandle::SharedPtr,
                                       const std::shared_ptr<const RequestRouteAction::Feedback> fb) {
      if (fb != nullptr) {
        tracker->RecordStage(fb->stage);
      }
    };
    opts.result_callback = [tracker](const RouteClient::WrappedResult& wrapped) {
      tracker->result.Set(wrapped);
    };
    client_->async_send_goal(goal, opts);
    return tracker;
  }

  auto SendCancelAsync(const RouteGoalHandle::SharedPtr& gh) -> std::shared_ptr<Waitable<std::int8_t>> {
    auto cancel_code = std::make_shared<Waitable<std::int8_t>>();
    client_->async_cancel_goal(gh,
                               [cancel_code](RouteClient::CancelResponse::SharedPtr resp) {
                                 if (resp != nullptr) {
                                   cancel_code->Set(resp->return_code);
                                 }
                               });
    return cancel_code;
  }

  auto WaitForServerGone(std::chrono::milliseconds timeout = kWaitTimeout) -> bool {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
      if (!client_->action_server_is_ready()) {
        return true;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return !client_->action_server_is_ready();
  }

  std::string                                               ns_;
  std::shared_ptr<rclcpp::Context>                          ctx_;
  rclcpp::Node::SharedPtr                                   server_node_;
  rclcpp::Node::SharedPtr                                   client_node_;
  rclcpp::CallbackGroup::SharedPtr                          client_cb_group_;
  RouteClient::SharedPtr                                    client_;
  std::shared_ptr<rclcpp::executors::MultiThreadedExecutor> exec_;
  std::thread                                               spin_thread_;
  std::unique_ptr<VisionEndpointRos2>                       endpoint_;
};

// test/p0-d/plan.md P0-D D1
TEST_F(VisionEndpointRos2Test, MapsSeatInfoStagesAndPreservesPartialRoutesOnNonZeroErrorCode) {
  auto state = std::make_shared<FakeControllerState>();
  ASSERT_TRUE(CreateEndpointAndSpin(std::make_unique<FakeVisionController>(state)));
  ASSERT_TRUE(endpoint_->Start());

  const auto tracker_ok = SendGoal(MakeGoalMsg("SEAT-D1-OK", 2u, 1u, 1u, 3u));
  const auto gh_ok      = tracker_ok->goal_resp.Wait();
  ASSERT_TRUE(gh_ok.has_value());
  ASSERT_NE(*gh_ok, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(1u));

  const auto accepted_ok = state->AcceptedRecords();
  ASSERT_EQ(accepted_ok.size(), 1u);
  EXPECT_EQ(accepted_ok[0].seat.seat_id, "SEAT-D1-OK");
  EXPECT_EQ(accepted_ok[0].seat.model, 2u);
  EXPECT_EQ(accepted_ok[0].seat.drive_type, 1u);
  EXPECT_EQ(accepted_ok[0].seat.side, 1u);
  EXPECT_EQ(accepted_ok[0].seat.material, 3u);
  const auto started_ok = state->StartedGoalIds();
  ASSERT_EQ(started_ok.size(), 1u);
  EXPECT_EQ(started_ok[0], accepted_ok[0].goal_id);

  state->EmitFeedback(Stage::kCapture);
  ASSERT_TRUE(tracker_ok->WaitFeedbackCount(1u));
  state->EmitFeedback(Stage::kSegmentation);
  ASSERT_TRUE(tracker_ok->WaitFeedbackCount(2u));
  state->EmitFeedback(Stage::kPolishing);
  ASSERT_TRUE(tracker_ok->WaitFeedbackCount(3u));
  EXPECT_EQ(tracker_ok->Stages(), (std::vector<std::uint8_t>{1u, 2u, 3u}));

  state->Complete(RouteResult{
      ActionResult::kSucceeded,
      0u,
      {CellRoute{"robot_1", R"({"ok":1})"}, CellRoute{"robot_2", R"({"ok":2})"}},
  });

  const auto res_ok = tracker_ok->result.Wait();
  ASSERT_TRUE(res_ok.has_value());
  EXPECT_EQ(res_ok->code, rclcpp_action::ResultCode::SUCCEEDED);
  ASSERT_NE(res_ok->result, nullptr);
  EXPECT_EQ(res_ok->result->error_code, 0u);
  ASSERT_EQ(res_ok->result->routes.size(), 2u);
  EXPECT_EQ(res_ok->result->routes[0].cell, "robot_1");
  EXPECT_EQ(res_ok->result->routes[0].route_json, R"({"ok":1})");
  EXPECT_EQ(res_ok->result->routes[1].cell, "robot_2");
  EXPECT_EQ(res_ok->result->routes[1].route_json, R"({"ok":2})");

  const auto tracker_err = SendGoal(MakeGoalMsg("SEAT-D1-ERR", 4u, 2u, 0u, 5u));
  const auto gh_err      = tracker_err->goal_resp.Wait();
  ASSERT_TRUE(gh_err.has_value());
  ASSERT_NE(*gh_err, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(2u));

  const auto accepted_err = state->AcceptedRecords();
  ASSERT_EQ(accepted_err.size(), 2u);
  EXPECT_EQ(accepted_err[1].seat.seat_id, "SEAT-D1-ERR");
  EXPECT_EQ(accepted_err[1].seat.model, 4u);
  EXPECT_EQ(accepted_err[1].seat.drive_type, 2u);
  EXPECT_EQ(accepted_err[1].seat.side, 0u);
  EXPECT_EQ(accepted_err[1].seat.material, 5u);

  state->Complete(RouteResult{
      ActionResult::kSucceeded,
      7u,
      {CellRoute{"robot_1", R"({"partial":1})"}, CellRoute{"robot_2", R"({"partial":2})"}},
  });

  const auto res_err = tracker_err->result.Wait();
  ASSERT_TRUE(res_err.has_value());
  EXPECT_EQ(res_err->code, rclcpp_action::ResultCode::SUCCEEDED);
  ASSERT_NE(res_err->result, nullptr);
  EXPECT_EQ(res_err->result->error_code, 7u);
  ASSERT_EQ(res_err->result->routes.size(), 2u);
  EXPECT_EQ(res_err->result->routes[0].cell, "robot_1");
  EXPECT_EQ(res_err->result->routes[0].route_json, R"({"partial":1})");
  EXPECT_EQ(res_err->result->routes[1].cell, "robot_2");
  EXPECT_EQ(res_err->result->routes[1].route_json, R"({"partial":2})");
}

// test/p0-d/plan.md P0-D D2
TEST_F(VisionEndpointRos2Test, RejectsGoalsWhileStoppedAndAllowsNullControllerFailClosed) {
  ASSERT_TRUE(CreateEndpointAndSpin(nullptr));
  EXPECT_FALSE(endpoint_->Start());
  const auto null_tracker = SendGoal(MakeGoalMsg("SEAT-NULL", 1u, 0u, 0u, 0u));
  const auto null_gh      = null_tracker->goal_resp.Wait();
  ASSERT_TRUE(null_gh.has_value());
  EXPECT_EQ(*null_gh, nullptr);
  endpoint_->Stop();
  endpoint_.reset();
  ASSERT_TRUE(WaitForServerGone());

  auto state = std::make_shared<FakeControllerState>();
  endpoint_  = std::make_unique<VisionEndpointRos2>(*server_node_,
                                                    "",
                                                    std::make_unique<FakeVisionController>(state));
  ASSERT_TRUE(client_->wait_for_action_server(kWaitTimeout));

  endpoint_->Stop();
  EXPECT_EQ(state->DeinitCalls(), 0u);

  const auto stopped_tracker = SendGoal(MakeGoalMsg("SEAT-STOP", 1u, 0u, 0u, 0u));
  const auto stopped_gh      = stopped_tracker->goal_resp.Wait();
  ASSERT_TRUE(stopped_gh.has_value());
  EXPECT_EQ(*stopped_gh, nullptr);
  EXPECT_EQ(state->TryAcceptCalls(), 0u);

  ASSERT_TRUE(endpoint_->Start());
  state->SetTryAcceptResult(false);

  const auto reject_tracker = SendGoal(MakeGoalMsg("SEAT-REJ", 1u, 0u, 0u, 0u));
  const auto reject_gh      = reject_tracker->goal_resp.Wait();
  ASSERT_TRUE(reject_gh.has_value());
  EXPECT_EQ(*reject_gh, nullptr);
  EXPECT_EQ(state->TryAcceptCalls(), 1u);
  EXPECT_EQ(state->StartCalls(), 0u);

  state->SetTryAcceptResult(true);
  const auto ok_tracker = SendGoal(MakeGoalMsg("SEAT-OK", 1u, 0u, 0u, 0u));
  const auto ok_gh      = ok_tracker->goal_resp.Wait();
  ASSERT_TRUE(ok_gh.has_value());
  ASSERT_NE(*ok_gh, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(1u));
  state->Complete(RouteResult{ActionResult::kSucceeded, 0u, {}});
  const auto ok_res = ok_tracker->result.Wait();
  ASSERT_TRUE(ok_res.has_value());
  EXPECT_EQ(ok_res->code, rclcpp_action::ResultCode::SUCCEEDED);
}

// test/p0-d/plan.md P0-D D3
TEST_F(VisionEndpointRos2Test, CancelAcceptedThenSucceededEndsWithoutRclError) {
  auto state = std::make_shared<FakeControllerState>();
  ASSERT_TRUE(CreateEndpointAndSpin(std::make_unique<FakeVisionController>(state)));
  ASSERT_TRUE(endpoint_->Start());

  state->SetCancelBehavior(true, false, false);
  const auto tracker_1 = SendGoal(MakeGoalMsg("SEAT-D3-1", 1u, 0u, 0u, 0u));
  const auto gh_1      = tracker_1->goal_resp.Wait();
  ASSERT_TRUE(gh_1.has_value());
  ASSERT_NE(*gh_1, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(1u));

  const auto cancel_1 = SendCancelAsync(*gh_1)->Wait();
  ASSERT_TRUE(cancel_1.has_value());
  EXPECT_EQ(*cancel_1, CancelRespCode::ERROR_NONE);

  state->Complete(RouteResult{
      ActionResult::kSucceeded,
      0u,
      {CellRoute{"robot_1", R"({"after_cancel":1})"}},
  });

  const auto res_1 = tracker_1->result.Wait();
  ASSERT_TRUE(res_1.has_value());
  EXPECT_EQ(res_1->code, rclcpp_action::ResultCode::SUCCEEDED);
  ASSERT_NE(res_1->result, nullptr);
  EXPECT_EQ(res_1->result->error_code, 0u);
  ASSERT_EQ(res_1->result->routes.size(), 1u);
  EXPECT_EQ(res_1->result->routes[0].route_json, R"({"after_cancel":1})");

  // Cancel race without kCanceling: complete kSucceeded before _cancel_goal() succeeds with routes;
  // rclcpp_action catches _cancel_goal() RCLError and turns cancel response into ERROR_REJECTED.
  state->SetCancelBehavior(true, true, false);
  const auto tracker_2 = SendGoal(MakeGoalMsg("SEAT-D3-2", 1u, 0u, 0u, 0u));
  const auto gh_2      = tracker_2->goal_resp.Wait();
  ASSERT_TRUE(gh_2.has_value());
  ASSERT_NE(*gh_2, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(2u));

  const auto cancel_2_future = SendCancelAsync(*gh_2);
  ASSERT_TRUE(state->WaitForCancelEntered());

  state->Complete(RouteResult{
      ActionResult::kSucceeded,
      0u,
      {CellRoute{"robot_1", R"({"during_cancel":1})"}},
  });
  state->AllowCancelFinish();

  const auto cancel_2 = cancel_2_future->Wait();
  ASSERT_TRUE(cancel_2.has_value());
  EXPECT_EQ(*cancel_2, CancelRespCode::ERROR_REJECTED);

  const auto res_2 = tracker_2->result.Wait();
  ASSERT_TRUE(res_2.has_value());
  EXPECT_EQ(res_2->code, rclcpp_action::ResultCode::SUCCEEDED);
  ASSERT_NE(res_2->result, nullptr);
  EXPECT_EQ(res_2->result->error_code, 0u);
  ASSERT_EQ(res_2->result->routes.size(), 1u);
  EXPECT_EQ(res_2->result->routes[0].route_json, R"({"during_cancel":1})");
}

// test/p0-d/plan.md P0-D D4
TEST_F(VisionEndpointRos2Test, InlineCanceledBeforeCancelGoalDeliversCanceled) {
  auto state = std::make_shared<FakeControllerState>();
  ASSERT_TRUE(CreateEndpointAndSpin(std::make_unique<FakeVisionController>(state)));
  ASSERT_TRUE(endpoint_->Start());

  state->SetCancelBehavior(true, false, true, RouteResult{ActionResult::kCanceled, 0u, {}});
  const auto tracker = SendGoal(MakeGoalMsg("SEAT-D4", 1u, 0u, 0u, 0u));
  const auto gh      = tracker->goal_resp.Wait();
  ASSERT_TRUE(gh.has_value());
  ASSERT_NE(*gh, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(1u));

  const auto cancel_code = SendCancelAsync(*gh)->Wait();
  ASSERT_TRUE(cancel_code.has_value());
  EXPECT_EQ(*cancel_code, CancelRespCode::ERROR_NONE);

  const auto res = tracker->result.Wait();
  ASSERT_TRUE(res.has_value());
  EXPECT_EQ(res->code, rclcpp_action::ResultCode::CANCELED);
  EXPECT_EQ(state->CancelCalls(), 1u);
}

// test/p0-d/plan.md P0-D D5
TEST_F(VisionEndpointRos2Test, FeedbackAfterCancelAcceptedIsDropped) {
  auto state = std::make_shared<FakeControllerState>();
  ASSERT_TRUE(CreateEndpointAndSpin(std::make_unique<FakeVisionController>(state)));
  ASSERT_TRUE(endpoint_->Start());

  state->SetCancelBehavior(true, false, false);
  const auto tracker = SendGoal(MakeGoalMsg("SEAT-D5", 1u, 0u, 0u, 0u));
  const auto gh      = tracker->goal_resp.Wait();
  ASSERT_TRUE(gh.has_value());
  ASSERT_NE(*gh, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(1u));

  const auto cancel_code = SendCancelAsync(*gh)->Wait();
  ASSERT_TRUE(cancel_code.has_value());
  EXPECT_EQ(*cancel_code, CancelRespCode::ERROR_NONE);

  EXPECT_NO_THROW(state->EmitFeedback(Stage::kPolishing));
  state->Complete(RouteResult{ActionResult::kCanceled, 0u, {}});

  const auto res = tracker->result.Wait();
  ASSERT_TRUE(res.has_value());
  EXPECT_EQ(res->code, rclcpp_action::ResultCode::CANCELED);
  EXPECT_TRUE(tracker->Stages().empty());
}

// test/p0-d/plan.md P0-D D6
TEST_F(VisionEndpointRos2Test, InlineCompleteFromCancelGoalDoesNotDeadlock) {
  auto state = std::make_shared<FakeControllerState>();
  ASSERT_TRUE(CreateEndpointAndSpin(std::make_unique<FakeVisionController>(state)));
  ASSERT_TRUE(endpoint_->Start());

  state->SetCancelBehavior(true, false, true, RouteResult{ActionResult::kCanceled, 0u, {}});
  const auto tracker_1 = SendGoal(MakeGoalMsg("SEAT-D6-1", 1u, 0u, 0u, 0u));
  const auto gh_1      = tracker_1->goal_resp.Wait();
  ASSERT_TRUE(gh_1.has_value());
  ASSERT_NE(*gh_1, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(1u));

  const auto cancel_code = SendCancelAsync(*gh_1)->Wait();
  ASSERT_TRUE(cancel_code.has_value());
  EXPECT_EQ(*cancel_code, CancelRespCode::ERROR_NONE);

  const auto res_1 = tracker_1->result.Wait();
  ASSERT_TRUE(res_1.has_value());
  EXPECT_EQ(res_1->code, rclcpp_action::ResultCode::CANCELED);

  const auto tracker_2 = SendGoal(MakeGoalMsg("SEAT-D6-2", 1u, 0u, 0u, 0u));
  const auto gh_2      = tracker_2->goal_resp.Wait();
  ASSERT_TRUE(gh_2.has_value());
  ASSERT_NE(*gh_2, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(2u));

  state->EmitFeedback(Stage::kCapture);
  ASSERT_TRUE(tracker_2->WaitFeedbackCount(1u));
  state->Complete(RouteResult{
      ActionResult::kSucceeded,
      0u,
      {CellRoute{"robot_1", R"({"ok":true})"}},
  });

  const auto res_2 = tracker_2->result.Wait();
  ASSERT_TRUE(res_2.has_value());
  EXPECT_EQ(res_2->code, rclcpp_action::ResultCode::SUCCEEDED);
}

// test/p0-d/plan.md P0-D D7
TEST_F(VisionEndpointRos2Test, DestructorWhileRunningRejectsLateGoalWithoutCtrlAccess) {
  auto state = std::make_shared<FakeControllerState>();
  ASSERT_TRUE(CreateEndpointAndSpin(std::make_unique<FakeVisionController>(state)));
  ASSERT_TRUE(endpoint_->Start());

  state->SetBlockDeinit(true);
  std::thread dtor_thread([this]() { endpoint_.reset(); });
  struct DtorGuard final {
    std::shared_ptr<FakeControllerState> state;
    std::thread&                         thread;
    ~DtorGuard() {
      state->AllowDeinitFinish();
      if (thread.joinable()) {
        thread.join();
      }
    }
  } dtor_guard{state, dtor_thread};
  ASSERT_TRUE(state->WaitForDeinitEntered());

  const std::size_t try_accept_before = state->TryAcceptCalls();
  const std::size_t start_before      = state->StartCalls();

  const auto during_tracker = SendGoal(MakeGoalMsg("SEAT-D7-DURING", 1u, 0u, 0u, 0u));
  const auto during_gh      = during_tracker->goal_resp.Wait(kShortTimeout);
  ASSERT_TRUE(during_gh.has_value());
  EXPECT_EQ(*during_gh, nullptr);

  state->AllowDeinitFinish();
  dtor_thread.join();

  EXPECT_TRUE(state->IsDestroyed());
  EXPECT_EQ(state->DeinitCalls(), 1u);

  const auto late_tracker = SendGoal(MakeGoalMsg("SEAT-D7-LATE", 1u, 0u, 0u, 0u));
  const auto late_gh      = late_tracker->goal_resp.Wait(kShortTimeout);
  if (late_gh.has_value()) {
    EXPECT_EQ(*late_gh, nullptr);
  }

  EXPECT_EQ(state->TryAcceptCalls(), try_accept_before);
  EXPECT_EQ(state->StartCalls(), start_before);
}

// test/p0-d/plan.md P0-D D8
TEST_F(VisionEndpointRos2Test, GoalDuringActiveIsRejected) {
  auto state = std::make_shared<FakeControllerState>();
  ASSERT_TRUE(CreateEndpointAndSpin(std::make_unique<FakeVisionController>(state)));
  ASSERT_TRUE(endpoint_->Start());

  const auto tracker_1 = SendGoal(MakeGoalMsg("SEAT-G1", 1u, 0u, 0u, 0u));
  const auto gh_1      = tracker_1->goal_resp.Wait();
  ASSERT_TRUE(gh_1.has_value());
  ASSERT_NE(*gh_1, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(1u));

  const auto tracker_2 = SendGoal(MakeGoalMsg("SEAT-G2", 1u, 0u, 0u, 0u));
  const auto gh_2      = tracker_2->goal_resp.Wait();
  ASSERT_TRUE(gh_2.has_value());
  EXPECT_EQ(*gh_2, nullptr);
  EXPECT_EQ(state->TryAcceptCalls(), 1u);
  EXPECT_EQ(state->StartCalls(), 1u);

  state->Complete(RouteResult{
      ActionResult::kSucceeded,
      0u,
      {CellRoute{"robot_1", R"({"g":1})"}},
  });

  const auto res_1 = tracker_1->result.Wait();
  ASSERT_TRUE(res_1.has_value());
  EXPECT_EQ(res_1->code, rclcpp_action::ResultCode::SUCCEEDED);
  ASSERT_NE(res_1->result, nullptr);
  EXPECT_EQ(res_1->result->error_code, 0u);
  ASSERT_EQ(res_1->result->routes.size(), 1u);
  EXPECT_EQ(res_1->result->routes[0].route_json, R"({"g":1})");
}

// test/p0-d/plan.md P0-D D9
TEST_F(VisionEndpointRos2Test, DestructorDeliversCanceledBeforeActionServerReset) {
  auto state = std::make_shared<FakeControllerState>();
  ASSERT_TRUE(CreateEndpointAndSpin(std::make_unique<FakeVisionController>(state)));
  ASSERT_TRUE(endpoint_->Start());

  const auto tracker = SendGoal(MakeGoalMsg("SEAT-D9", 1u, 0u, 0u, 0u));
  const auto gh      = tracker->goal_resp.Wait();
  ASSERT_TRUE(gh.has_value());
  ASSERT_NE(*gh, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(1u));
  (void)client_->async_get_result(*gh);
  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  endpoint_.reset();

  EXPECT_TRUE(state->IsDestroyed());
  EXPECT_EQ(state->DeinitCalls(), 1u);

  const auto res = tracker->result.Wait();
  ASSERT_TRUE(res.has_value());
  EXPECT_EQ(res->code, rclcpp_action::ResultCode::CANCELED);
}

// test/p0-d/plan.md P0-D D10
TEST_F(VisionEndpointRos2Test, DestructorOrderCtrlThenServerThenCallbackGroup) {
  auto state = std::make_shared<FakeControllerState>();
  ASSERT_TRUE(CreateEndpointAndSpin(std::make_unique<FakeVisionController>(state)));

  std::atomic<bool> server_ready_at_ctrl_dtor{false};
  state->SetDtorProbe([this, &server_ready_at_ctrl_dtor]() {
    server_ready_at_ctrl_dtor.store(client_->action_server_is_ready(), std::memory_order_release);
  });

  ASSERT_TRUE(endpoint_->Start());
  const auto tracker_1 = SendGoal(MakeGoalMsg("SEAT-D10-1", 1u, 0u, 0u, 0u));
  const auto gh_1      = tracker_1->goal_resp.Wait();
  ASSERT_TRUE(gh_1.has_value());
  ASSERT_NE(*gh_1, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(1u));
  state->Complete(RouteResult{ActionResult::kSucceeded, 0u, {}});
  const auto res_1 = tracker_1->result.Wait();
  ASSERT_TRUE(res_1.has_value());
  EXPECT_EQ(res_1->code, rclcpp_action::ResultCode::SUCCEEDED);

  endpoint_->Stop();
  EXPECT_EQ(state->DeinitCalls(), 1u);
  EXPECT_FALSE(state->IsDestroyed());

  ASSERT_TRUE(endpoint_->Start());
  EXPECT_EQ(state->InitCalls(), 2u);

  const auto tracker_2 = SendGoal(MakeGoalMsg("SEAT-D10-2", 1u, 0u, 0u, 0u));
  const auto gh_2      = tracker_2->goal_resp.Wait();
  ASSERT_TRUE(gh_2.has_value());
  ASSERT_NE(*gh_2, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(2u));
  (void)client_->async_get_result(*gh_2);
  std::this_thread::sleep_for(std::chrono::milliseconds(50));

  endpoint_.reset();

  EXPECT_TRUE(state->IsDestroyed());
  EXPECT_TRUE(server_ready_at_ctrl_dtor.load(std::memory_order_acquire));
  EXPECT_EQ(state->Events(), (std::vector<std::string>{"deinit", "deinit", "ctrl_dtor"}));

  const auto res_2 = tracker_2->result.Wait();
  ASSERT_TRUE(res_2.has_value());
  EXPECT_EQ(res_2->code, rclcpp_action::ResultCode::CANCELED);
  EXPECT_TRUE(WaitForServerGone());
}

// test/p0-d/plan.md P0-D D11
TEST_F(VisionEndpointRos2Test, NextGoalAfterCompleteIsAccepted) {
  auto state = std::make_shared<FakeControllerState>();
  ASSERT_TRUE(CreateEndpointAndSpin(std::make_unique<FakeVisionController>(state)));
  ASSERT_TRUE(endpoint_->Start());

  const auto tracker_1 = SendGoal(MakeGoalMsg("SEAT-D11-1", 1u, 0u, 0u, 0u));
  const auto gh_1      = tracker_1->goal_resp.Wait();
  ASSERT_TRUE(gh_1.has_value());
  ASSERT_NE(*gh_1, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(1u));

  state->Complete(RouteResult{
      ActionResult::kSucceeded,
      0u,
      {CellRoute{"robot_1", R"({"seq":1})"}},
  });
  const auto res_1 = tracker_1->result.Wait();
  ASSERT_TRUE(res_1.has_value());
  EXPECT_EQ(res_1->code, rclcpp_action::ResultCode::SUCCEEDED);

  const auto tracker_2 = SendGoal(MakeGoalMsg("SEAT-D11-2", 1u, 0u, 0u, 0u));
  const auto gh_2      = tracker_2->goal_resp.Wait();
  ASSERT_TRUE(gh_2.has_value());
  ASSERT_NE(*gh_2, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(2u));

  const auto accepted = state->AcceptedRecords();
  ASSERT_EQ(accepted.size(), 2u);
  EXPECT_NE(accepted[0].goal_id, accepted[1].goal_id);

  state->Complete(RouteResult{
      ActionResult::kSucceeded,
      0u,
      {CellRoute{"robot_1", R"({"seq":2})"}},
  });
  const auto res_2 = tracker_2->result.Wait();
  ASSERT_TRUE(res_2.has_value());
  EXPECT_EQ(res_2->code, rclcpp_action::ResultCode::SUCCEEDED);
  ASSERT_NE(res_2->result, nullptr);
  ASSERT_EQ(res_2->result->routes.size(), 1u);
  EXPECT_EQ(res_2->result->routes[0].route_json, R"({"seq":2})");
}

// test/p0-d/plan.md P0-D D12
TEST_F(VisionEndpointRos2Test, StopDuringActiveCancelsGoalAndAllowsRestart) {
  auto state = std::make_shared<FakeControllerState>();
  ASSERT_TRUE(CreateEndpointAndSpin(std::make_unique<FakeVisionController>(state)));
  ASSERT_TRUE(endpoint_->Start());

  const auto tracker_1 = SendGoal(MakeGoalMsg("SEAT-D12-1", 1u, 0u, 0u, 0u));
  const auto gh_1      = tracker_1->goal_resp.Wait();
  ASSERT_TRUE(gh_1.has_value());
  ASSERT_NE(*gh_1, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(1u));

  endpoint_->Stop();
  EXPECT_EQ(state->DeinitCalls(), 1u);

  const auto res_1 = tracker_1->result.Wait();
  ASSERT_TRUE(res_1.has_value());
  EXPECT_EQ(res_1->code, rclcpp_action::ResultCode::CANCELED);

  EXPECT_TRUE(endpoint_->Start());
  EXPECT_EQ(state->InitCalls(), 2u);

  const auto tracker_2 = SendGoal(MakeGoalMsg("SEAT-D12-2", 1u, 0u, 0u, 0u));
  const auto gh_2      = tracker_2->goal_resp.Wait();
  ASSERT_TRUE(gh_2.has_value());
  ASSERT_NE(*gh_2, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(2u));

  state->Complete(RouteResult{
      ActionResult::kSucceeded,
      0u,
      {CellRoute{"robot_1", R"({"restarted":1})"}},
  });

  const auto res_2 = tracker_2->result.Wait();
  ASSERT_TRUE(res_2.has_value());
  EXPECT_EQ(res_2->code, rclcpp_action::ResultCode::SUCCEEDED);
  ASSERT_NE(res_2->result, nullptr);
  ASSERT_EQ(res_2->result->routes.size(), 1u);
  EXPECT_EQ(res_2->result->routes[0].route_json, R"({"restarted":1})");
}

// test/p0-d/plan.md P0-D D13
TEST_F(VisionEndpointRos2Test, DuplicateStartReturnsFalseWithoutStateChange) {
  auto state = std::make_shared<FakeControllerState>();
  ASSERT_TRUE(CreateEndpointAndSpin(std::make_unique<FakeVisionController>(state)));
  ASSERT_TRUE(endpoint_->Start());
  EXPECT_EQ(state->InitCalls(), 1u);

  const auto tracker = SendGoal(MakeGoalMsg("SEAT-D13", 1u, 0u, 0u, 0u));
  const auto gh      = tracker->goal_resp.Wait();
  ASSERT_TRUE(gh.has_value());
  ASSERT_NE(*gh, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(1u));

  EXPECT_FALSE(endpoint_->Start());
  EXPECT_EQ(state->InitCalls(), 1u);

  state->Complete(RouteResult{
      ActionResult::kSucceeded,
      0u,
      {CellRoute{"robot_1", R"({"alive":1})"}},
  });

  const auto res = tracker->result.Wait();
  ASSERT_TRUE(res.has_value());
  EXPECT_EQ(res->code, rclcpp_action::ResultCode::SUCCEEDED);
  ASSERT_NE(res->result, nullptr);
  ASSERT_EQ(res->result->routes.size(), 1u);
  EXPECT_EQ(res->result->routes[0].route_json, R"({"alive":1})");
}

// test/p0-d/plan.md P0-D D14
TEST_F(VisionEndpointRos2Test, StopWhileStartingWaitsAndPreventsLeak) {
  auto state = std::make_shared<FakeControllerState>();
  state->SetBlockInit(true);
  state->SetInitResult(true);
  ASSERT_TRUE(CreateEndpointAndSpin(std::make_unique<FakeVisionController>(state)));

  Waitable<bool> start_res;
  Waitable<bool> stop_started;
  Waitable<bool> stop_done;

  std::thread start_thread([this, &start_res]() {
    start_res.Set(endpoint_->Start());
  });
  std::thread stop_thread;
  struct ThreadGuard final {
    std::shared_ptr<FakeControllerState> state;
    std::thread&                         start;
    std::thread&                         stop;
    ~ThreadGuard() {
      state->AllowInitFinish();
      if (start.joinable()) {
        start.join();
      }
      if (stop.joinable()) {
        stop.join();
      }
    }
  } thread_guard{state, start_thread, stop_thread};
  ASSERT_TRUE(state->WaitForInitEntered());

  stop_thread = std::thread([this, &stop_started, &stop_done]() {
    stop_started.Set(true);
    endpoint_->Stop();
    stop_done.Set(true);
  });
  ASSERT_TRUE(stop_started.Wait().has_value());

  EXPECT_FALSE(stop_done.Wait(kHoldWindow).has_value());
  EXPECT_EQ(state->DeinitCalls(), 0u);

  state->AllowInitFinish();
  start_thread.join();
  stop_thread.join();

  const auto started = start_res.Wait();
  ASSERT_TRUE(started.has_value());
  EXPECT_TRUE(*started);
  EXPECT_TRUE(stop_done.IsSet());
  EXPECT_EQ(state->InitCalls(), 1u);
  EXPECT_EQ(state->DeinitCalls(), 1u);

  const auto tracker = SendGoal(MakeGoalMsg("SEAT-D14", 1u, 0u, 0u, 0u));
  const auto gh      = tracker->goal_resp.Wait();
  ASSERT_TRUE(gh.has_value());
  EXPECT_EQ(*gh, nullptr);
  EXPECT_EQ(state->TryAcceptCalls(), 0u);
}

// test/p0-d/plan.md P0-D D15
TEST_F(VisionEndpointRos2Test, FailedInitializeReturnsToStoppedAndStopReturns) {
  auto state = std::make_shared<FakeControllerState>();
  state->SetInitResult(false);
  ASSERT_TRUE(CreateEndpointAndSpin(std::make_unique<FakeVisionController>(state)));

  EXPECT_FALSE(endpoint_->Start());
  EXPECT_EQ(state->InitCalls(), 1u);

  endpoint_->Stop();
  EXPECT_EQ(state->DeinitCalls(), 0u);

  const auto rej_tracker = SendGoal(MakeGoalMsg("SEAT-D15-REJ", 1u, 0u, 0u, 0u));
  const auto rej_gh      = rej_tracker->goal_resp.Wait();
  ASSERT_TRUE(rej_gh.has_value());
  EXPECT_EQ(*rej_gh, nullptr);
  EXPECT_EQ(state->TryAcceptCalls(), 0u);

  state->SetInitResult(true);
  EXPECT_TRUE(endpoint_->Start());
  EXPECT_EQ(state->InitCalls(), 2u);

  const auto ok_tracker = SendGoal(MakeGoalMsg("SEAT-D15-OK", 1u, 0u, 0u, 0u));
  const auto ok_gh      = ok_tracker->goal_resp.Wait();
  ASSERT_TRUE(ok_gh.has_value());
  ASSERT_NE(*ok_gh, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(1u));

  state->Complete(RouteResult{ActionResult::kSucceeded, 0u, {}});
  const auto res = ok_tracker->result.Wait();
  ASSERT_TRUE(res.has_value());
  EXPECT_EQ(res->code, rclcpp_action::ResultCode::SUCCEEDED);
}

// test/p0-d/plan.md P0-D D16
TEST_F(VisionEndpointRos2Test, StopWhileCancelGoalInFlightDrainsBeforeDeinitialize) {
  auto state = std::make_shared<FakeControllerState>();
  ASSERT_TRUE(CreateEndpointAndSpin(std::make_unique<FakeVisionController>(state)));
  ASSERT_TRUE(endpoint_->Start());

  const auto tracker_1 = SendGoal(MakeGoalMsg("SEAT-D16-1", 1u, 0u, 0u, 0u));
  const auto gh_1      = tracker_1->goal_resp.Wait();
  ASSERT_TRUE(gh_1.has_value());
  ASSERT_NE(*gh_1, nullptr);
  ASSERT_TRUE(state->WaitForStartCalls(1u));

  state->SetCancelBehavior(true, true, false);
  auto cancel_future = client_->async_cancel_goal(*gh_1);
  ASSERT_TRUE(state->WaitForCancelEntered());

  Waitable<bool> stop_started;
  Waitable<bool> stop_done;
  std::thread    stop_thread([this, &stop_started, &stop_done]() {
    stop_started.Set(true);
    endpoint_->Stop();
    stop_done.Set(true);
  });
  struct DrainGuard final {
    std::shared_ptr<FakeControllerState> state;
    std::thread&                         stop;
    ~DrainGuard() {
      state->AllowCancelFinish();
      if (stop.joinable()) {
        stop.join();
      }
    }
  } drain_guard{state, stop_thread};

  ASSERT_TRUE(stop_started.Wait().has_value());
  EXPECT_FALSE(stop_done.Wait(kHoldWindow).has_value());
  EXPECT_EQ(state->DeinitCalls(), 0u);

  state->AllowCancelFinish();
  stop_thread.join();

  EXPECT_TRUE(stop_done.IsSet());
  EXPECT_EQ(state->DeinitCalls(), 1u);
  ASSERT_EQ(cancel_future.wait_for(kWaitTimeout), std::future_status::ready);

  const auto res_1 = tracker_1->result.Wait();
  ASSERT_TRUE(res_1.has_value());
  EXPECT_EQ(res_1->code, rclcpp_action::ResultCode::CANCELED);

  EXPECT_TRUE(endpoint_->Start());
  EXPECT_EQ(state->InitCalls(), 2u);
}

} // namespace
} // namespace vision::ros2
