#include <gtest/gtest.h>
#include <plaif_logger/logger.h>
#include <plaif_vision_container/request-route-server.h>
#include <plaif_vision_container/route-schema.h>
#include <sw_segmentation/wrinkle-segmenter-factory.h>
#include <sw_zivid_camera/zivid-camera-factory.h>

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <rclcpp/rclcpp.hpp>
#include <rclcpp_action/rclcpp_action.hpp>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace plaif_vision_container {
namespace {

using RequestRoute = plaif_steam_msgs::action::RequestRoute;
using ClientGoalHandle = rclcpp_action::ClientGoalHandle<RequestRoute>;

class RclcppEnvironment final : public ::testing::Environment {
 public:
  void SetUp() override {
    setenv("ROS_AUTOMATIC_DISCOVERY_RANGE", "LOCALHOST", 1);
    const auto log_root = std::filesystem::temp_directory_path() / "plaif_vision_action_test_logs";
    std::filesystem::remove_all(log_root);
    setenv("PLAIF_LOG_DIR", log_root.c_str(), 1);
    logger_ = plaif::logger::Configure("request_route_action_test");
    if (!rclcpp::ok()) {
      rclcpp::init(0, nullptr);
    }
  }

  void TearDown() override {
    if (rclcpp::ok()) {
      rclcpp::shutdown();
    }
    if (logger_ != nullptr) {
      logger_->flush();
    }
  }

 private:
  std::shared_ptr<spdlog::logger> logger_;
};

auto* const kRclcppEnv = ::testing::AddGlobalTestEnvironment(new RclcppEnvironment());

class FaultInjectionCamera final : public sw_zivid_camera::IZividCamera {
 public:
  auto Connect() -> sw_zivid_camera::ZividCamErr override { return sw_zivid_camera::ZividCamErr::kOk; }
  auto Disconnect() noexcept -> void override {}
  auto State() const noexcept -> sw_zivid_camera::ZividCamState override { return sw_zivid_camera::ZividCamState::kReady; }

  auto Capture(const sw_zivid_camera::ZividCaptureReq&,
               sw_zivid_camera::ZividFrameBuf& out_buf) -> sw_zivid_camera::ZividCaptureRes override {
    if (out_buf.rgb_data != nullptr && out_buf.normal_xyz_data != nullptr && out_buf.snr_data != nullptr) {
      out_buf.rgb_data[0] = 64U;
      out_buf.normal_xyz_data[2] = 1.0F;
      out_buf.snr_data[0] = 18.5F;
    }
    return {sw_zivid_camera::ZividCamErr::kOk, 4, 4, "ZVD-SIM-FAULT", ""};
  }
};

class BlockingCamera final : public sw_zivid_camera::IZividCamera {
 public:
  auto Connect() -> sw_zivid_camera::ZividCamErr override { return sw_zivid_camera::ZividCamErr::kOk; }
  auto Disconnect() noexcept -> void override {}
  auto State() const noexcept -> sw_zivid_camera::ZividCamState override { return sw_zivid_camera::ZividCamState::kReady; }

  auto Capture(const sw_zivid_camera::ZividCaptureReq&,
               sw_zivid_camera::ZividFrameBuf& out_buf) -> sw_zivid_camera::ZividCaptureRes override {
    if (block_once) {
      block_once = false;
      {
        std::lock_guard<std::mutex> lock(mtx);
        entered = true;
      }
      cv.notify_all();
      std::unique_lock<std::mutex> lock(mtx);
      cv.wait(lock, [this]() { return release; });
    }
    if (out_buf.rgb_data != nullptr && out_buf.normal_xyz_data != nullptr && out_buf.snr_data != nullptr) {
      out_buf.rgb_data[0] = 32U;
      out_buf.normal_xyz_data[2] = 1.0F;
      out_buf.snr_data[0] = 19.0F;
    }
    return {sw_zivid_camera::ZividCamErr::kOk, 4, 4, "ZVD-SIM-BLK", ""};
  }

  void WaitEntered() {
    std::unique_lock<std::mutex> lock(mtx);
    cv.wait(lock, [this]() { return entered; });
  }

  void Release() {
    {
      std::lock_guard<std::mutex> lock(mtx);
      release = true;
    }
    cv.notify_all();
  }

  bool block_once{true};

 private:
  std::mutex mtx;
  std::condition_variable cv;
  bool entered{false};
  bool release{false};
};

class FaultInjectionSegmenter final : public sw_segmentation::IWrinkleSegmenter {
 public:
  auto Initialize() -> sw_segmentation::SegStatus override { return {}; }
  auto State() const noexcept -> sw_segmentation::SegState override { return sw_segmentation::SegState::kReady; }

  auto Segment(const sw_segmentation::NormalSnrView&,
               const sw_segmentation::SegParams&,
               sw_segmentation::MaskBuf&) -> sw_segmentation::SegStatus override {
    return {sw_segmentation::SegErr::kGpuFault, "simulated cuda inference timeout"};
  }

  auto Shutdown() noexcept -> void override {}
};

class BlindSpotStubPolisher final : public IPolishing {
 public:
  auto ComputeWaypoints(const PolishingReq&) -> PolishingRes override { return {PolishingErr::kPlanningFailed, {}, {}, "should not run normal path"}; }

  auto ComputeBlindSpotWaypoints(const SeatSpec&) -> PolishingRes override {
    return {PolishingErr::kOk, {CellWaypointPlan{"robot_1", {PolishingWaypoint{0U, ArmId::kArmL, WaypointPose{55.0, 15.0, 35.0, 0.0, 0.0, 0.0}, 80.0, true}}}}, {}, "blind_spot_fallback"};
  }
};

class SimplePolisher final : public IPolishing {
 public:
  auto ComputeWaypoints(const PolishingReq& req) -> PolishingRes override {
    return {PolishingErr::kOk, {CellWaypointPlan{"robot_1", {PolishingWaypoint{0U, ArmId::kArmL, WaypointPose{1.0, 2.0, 3.0, 0.0, 0.0, 0.0}, 100.0, true}}}}, {}, req.seat.seat_id};
  }

  auto ComputeBlindSpotWaypoints(const SeatSpec&) -> PolishingRes override { return {}; }
};

class NullArtifactWriter final : public IArtifactWriter {
 public:
  auto WriteSeatArtifacts(const ArtifactBundleView&) -> bool override { return true; }
};

class SpinHarness final {
 public:
  SpinHarness(std::shared_ptr<RequestRouteServer> server,
              std::shared_ptr<rclcpp::Node> client_node)
      : server_(std::move(server)),
        client_node_(std::move(client_node)) {
    exec_.add_node(server_);
    exec_.add_node(client_node_);
    spin_thread_ = std::thread([this]() { exec_.spin(); });
  }

  ~SpinHarness() {
    exec_.cancel();
    if (spin_thread_.joinable()) {
      spin_thread_.join();
    }
  }

 private:
  std::shared_ptr<RequestRouteServer> server_;
  std::shared_ptr<rclcpp::Node> client_node_;
  rclcpp::executors::MultiThreadedExecutor exec_;
  std::thread spin_thread_;
};

// test/p0-a/plan.md P0-A A7
TEST(RequestRouteActionTest,
     ProcessesRequestRouteGoalAndEmitsStageFeedbackAndCellRoutes) {
  SteamVisionConfig cfg{};
  cfg.session = VisionSessionCfg{4, 4, "/etc/plaif/pj_hyundai_steam/camera/2_plus_lr110.yml", {}};
  cfg.camera.default_settings_yml = cfg.session.settings_yml_path;
  cfg.use_logging_stubs = true;
  cfg.config_dir = "/etc/plaif/pj_hyundai_steam";

  auto server = std::make_shared<RequestRouteServer>(cfg);
  ASSERT_STREQ(server->ActionName(), kRequestRouteActionName);
  auto client_node = std::make_shared<rclcpp::Node>("request_route_test_client_a7");
  auto client = rclcpp_action::create_client<RequestRoute>(client_node, kRequestRouteActionName);
  SpinHarness harness(server, client_node);

  ASSERT_TRUE(client->wait_for_action_server(std::chrono::seconds(5)));

  RequestRoute::Goal goal{};
  goal.seat.seat_id = "SEAT20261217B";
  goal.seat.model = 1U;
  goal.seat.drive_type = 1U;
  goal.seat.side = 2U;
  goal.seat.material = 3U;

  std::mutex fb_mtx;
  std::condition_variable fb_cv;
  std::vector<std::uint8_t> stages;
  bool result_callback_seen = false;
  bool all_feedback_before_result = true;

  rclcpp_action::Client<RequestRoute>::SendGoalOptions opts{};
  opts.feedback_callback = [&fb_mtx, &fb_cv, &stages, &result_callback_seen, &all_feedback_before_result](ClientGoalHandle::SharedPtr, const std::shared_ptr<const RequestRoute::Feedback> fb) {
    std::lock_guard<std::mutex> lock(fb_mtx);
    if (result_callback_seen) {
      all_feedback_before_result = false;
    }
    stages.push_back(fb->stage);
    fb_cv.notify_all();
  };
  opts.result_callback = [&fb_mtx, &fb_cv, &result_callback_seen](const ClientGoalHandle::WrappedResult&) {
    std::lock_guard<std::mutex> lock(fb_mtx);
    result_callback_seen = true;
    fb_cv.notify_all();
  };

  auto goal_future = client->async_send_goal(goal, opts);
  ASSERT_EQ(goal_future.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  auto goal_handle = goal_future.get();
  ASSERT_NE(goal_handle, nullptr);

  auto result_future = client->async_get_result(goal_handle);
  ASSERT_EQ(result_future.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  const auto wrapped = result_future.get();
  EXPECT_EQ(wrapped.code, rclcpp_action::ResultCode::SUCCEEDED);
  EXPECT_EQ(wrapped.result->error_code, 0U);
  ASSERT_EQ(wrapped.result->routes.size(), 2U);
  EXPECT_EQ(wrapped.result->routes[0].cell, "robot_1");
  EXPECT_EQ(wrapped.result->routes[1].cell, "robot_2");
  EXPECT_TRUE(ValidateWrinkleRouteJson(wrapped.result->routes[0].route_json).valid);
  EXPECT_TRUE(ValidateWrinkleRouteJson(wrapped.result->routes[1].route_json).valid);
  EXPECT_NE(wrapped.result->routes[0].route_json.find("\"leftMove\""), std::string::npos);

  {
    std::unique_lock<std::mutex> lock(fb_mtx);
    fb_cv.wait_for(lock, std::chrono::seconds(2), [&stages, &result_callback_seen]() { return result_callback_seen && stages.size() >= 3U; });
    EXPECT_TRUE(all_feedback_before_result);
    EXPECT_EQ(stages, (std::vector<std::uint8_t>{kStageCapture, kStageWrinkleDetect, kStageRouteCalc}));
  }

  const auto daily_logger = spdlog::default_logger();
  if (daily_logger != nullptr) {
    daily_logger->flush();
  }
  const auto log_file = plaif::logger::CurrentLogDirectory() / "request_route_action_test.log";
  std::ifstream ifs(log_file);
  ASSERT_TRUE(ifs.is_open());
  std::ostringstream ss;
  ss << ifs.rdbuf();
  const std::string log_text = ss.str();
  EXPECT_NE(log_text.find("[Action Goal Accepted]"), std::string::npos);
  EXPECT_NE(log_text.find("step=1/3 stage=1 key=capture label=촬영"), std::string::npos);
  EXPECT_NE(log_text.find("step=2/3 stage=2 key=segmentation label=주름 검출"), std::string::npos);
  EXPECT_NE(log_text.find("step=3/3 stage=3 key=polishing label=경로 계산"), std::string::npos);
  EXPECT_NE(log_text.find("[Action Result]"), std::string::npos);
}

// test/p0-a/plan.md P0-A A8
TEST(RequestRouteActionTest,
     AcceptsCooperativeCancelAndRejectsConcurrentGoal) {
  auto blocking_cam = std::make_shared<BlockingCamera>();
  auto seg = sw_segmentation::CreateLoggingStubWrinkleSegmenter();
  ASSERT_EQ(seg->Initialize().err, sw_segmentation::SegErr::kOk);
  auto polisher = std::make_shared<SimplePolisher>();
  auto writer = std::make_shared<NullArtifactWriter>();
  VisionSessionCfg session_cfg{4, 4, "/etc/plaif/lr110.yml", {}};
  session_cfg.cell_names = {"robot_1"};
  auto session = BuildVisionSessionWithDeps(session_cfg, blocking_cam, seg, polisher, writer);

  auto server = std::make_shared<RequestRouteServer>(session, RequestRouteServerCfg{"/etc/plaif/pj_hyundai_steam", true, 10, 10, false, 1000, {"robot_1"}});
  auto client_node = std::make_shared<rclcpp::Node>("request_route_test_client_a8");
  auto client = rclcpp_action::create_client<RequestRoute>(client_node, kRequestRouteActionName);
  SpinHarness harness(server, client_node);

  ASSERT_TRUE(client->wait_for_action_server(std::chrono::seconds(5)));

  RequestRoute::Goal first_goal{};
  first_goal.seat.seat_id = "SEAT_FIRST";
  auto first_goal_future = client->async_send_goal(first_goal);
  ASSERT_EQ(first_goal_future.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  auto first_handle = first_goal_future.get();
  ASSERT_NE(first_handle, nullptr);

  blocking_cam->WaitEntered();

  RequestRoute::Goal second_goal{};
  second_goal.seat.seat_id = "SEAT_BUSY";
  auto second_goal_future = client->async_send_goal(second_goal);
  ASSERT_EQ(second_goal_future.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  EXPECT_EQ(second_goal_future.get(), nullptr);

  const auto cancel_start = std::chrono::steady_clock::now();
  auto cancel_future = client->async_cancel_goal(first_handle);
  ASSERT_EQ(cancel_future.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  const auto cancel_resp = cancel_future.get();
  EXPECT_EQ(cancel_resp->return_code, action_msgs::srv::CancelGoal_Response::ERROR_NONE);

  blocking_cam->Release();

  auto first_result_future = client->async_get_result(first_handle);
  ASSERT_EQ(first_result_future.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  const auto cancel_elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - cancel_start).count();
  const auto wrapped = first_result_future.get();
  EXPECT_LE(cancel_elapsed_ms, 1000);
  EXPECT_EQ(wrapped.code, rclcpp_action::ResultCode::CANCELED);
  EXPECT_EQ(wrapped.result->error_code, static_cast<std::uint8_t>(VisionAlarmCode::kCanceled));
  ASSERT_EQ(wrapped.result->routes.size(), 1U);
  EXPECT_TRUE(ValidateWrinkleRouteJson(wrapped.result->routes[0].route_json).valid);
  EXPECT_FALSE(server->RestartRequested());

  RequestRoute::Goal followup_goal{};
  followup_goal.seat.seat_id = "SEAT_AFTER_CANCEL";
  auto followup_future = client->async_send_goal(followup_goal);
  ASSERT_EQ(followup_future.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  auto followup_handle = followup_future.get();
  ASSERT_NE(followup_handle, nullptr);
  auto followup_result = client->async_get_result(followup_handle);
  ASSERT_EQ(followup_result.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  const auto followup_wrapped = followup_result.get();
  EXPECT_EQ(followup_wrapped.code, rclcpp_action::ResultCode::SUCCEEDED);
  EXPECT_EQ(followup_wrapped.result->error_code, 0U);
}

// test/p0-a/plan.md P0-A A9
TEST(RequestRouteActionTest,
     EmitsStageFeedbackAndBlindSpotFallbackOnGpuFault) {
  auto cam = std::make_shared<FaultInjectionCamera>();
  auto seg = std::make_shared<FaultInjectionSegmenter>();
  auto polisher = std::make_shared<BlindSpotStubPolisher>();
  auto writer = std::make_shared<NullArtifactWriter>();
  VisionSessionCfg session_cfg{4, 4, "/etc/plaif/lr110.yml", {}};
  session_cfg.cell_names = {"robot_1"};
  auto session = BuildVisionSessionWithDeps(session_cfg, cam, seg, polisher, writer);

  auto server = std::make_shared<RequestRouteServer>(session, RequestRouteServerCfg{"/etc/plaif/pj_hyundai_steam", false, 10, 10, false, 1000, {"robot_1"}});
  auto client_node = std::make_shared<rclcpp::Node>("request_route_test_client_a9");
  auto client = rclcpp_action::create_client<RequestRoute>(client_node, kRequestRouteActionName);
  SpinHarness harness(server, client_node);

  ASSERT_TRUE(client->wait_for_action_server(std::chrono::seconds(5)));

  std::mutex fb_mtx;
  std::condition_variable fb_cv;
  std::vector<std::uint8_t> stages;
  rclcpp_action::Client<RequestRoute>::SendGoalOptions opts{};
  opts.feedback_callback = [&fb_mtx, &fb_cv, &stages](ClientGoalHandle::SharedPtr, const std::shared_ptr<const RequestRoute::Feedback> fb) {
    std::lock_guard<std::mutex> lock(fb_mtx);
    stages.push_back(fb->stage);
    fb_cv.notify_all();
  };

  RequestRoute::Goal goal{};
  goal.seat.seat_id = "SEAT_GPU_FAULT";
  auto goal_future = client->async_send_goal(goal, opts);
  ASSERT_EQ(goal_future.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  auto goal_handle = goal_future.get();
  ASSERT_NE(goal_handle, nullptr);

  auto result_future = client->async_get_result(goal_handle);
  ASSERT_EQ(result_future.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  const auto wrapped = result_future.get();
  EXPECT_EQ(wrapped.code, rclcpp_action::ResultCode::SUCCEEDED);
  EXPECT_EQ(wrapped.result->error_code, static_cast<std::uint8_t>(VisionAlarmCode::kGpuFaultFallback));
  ASSERT_EQ(wrapped.result->routes.size(), 1U);
  EXPECT_EQ(wrapped.result->routes[0].cell, "robot_1");
  EXPECT_TRUE(ValidateWrinkleRouteJson(wrapped.result->routes[0].route_json).valid);
  EXPECT_NE(wrapped.result->routes[0].route_json.find("blind_spot_waypoints"), std::string::npos);

  {
    std::unique_lock<std::mutex> lock(fb_mtx);
    fb_cv.wait_for(lock, std::chrono::seconds(2), [&stages]() { return stages.size() >= 3U; });
    EXPECT_EQ(stages, (std::vector<std::uint8_t>{kStageCapture, kStageWrinkleDetect, kStageRouteCalc}));
  }

  EXPECT_TRUE(server->RestartRequested());

  RequestRoute::Goal post_fault_goal{};
  post_fault_goal.seat.seat_id = "SEAT_AFTER_FAULT";
  auto post_fault_future = client->async_send_goal(post_fault_goal);
  ASSERT_EQ(post_fault_future.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  EXPECT_EQ(post_fault_future.get(), nullptr);
}

}
}
