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
#include <memory>
#include <mutex>
#include <rclcpp/rclcpp.hpp>
#include <rclcpp_action/rclcpp_action.hpp>
#include <string>
#include <thread>

namespace plaif_vision_container {
namespace {

using RequestRoute = plaif_steam_msgs::action::RequestRoute;

class CancelTestEnv final : public ::testing::Environment {
 public:
  void SetUp() override {
    setenv("ROS_AUTOMATIC_DISCOVERY_RANGE", "LOCALHOST", 1);
    const auto log_root = std::filesystem::temp_directory_path() / "plaif_vision_cancel_test_logs";
    std::filesystem::remove_all(log_root);
    setenv("PLAIF_LOG_DIR", log_root.c_str(), 1);
    logger_ = plaif::logger::Configure("request_route_cancel_test");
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

auto* const kCancelTestEnv = ::testing::AddGlobalTestEnvironment(new CancelTestEnv());

class FastCamera final : public sw_zivid_camera::IZividCamera {
 public:
  auto Connect() -> sw_zivid_camera::ZividCamErr override { return sw_zivid_camera::ZividCamErr::kOk; }
  auto Disconnect() noexcept -> void override {}
  auto State() const noexcept -> sw_zivid_camera::ZividCamState override { return sw_zivid_camera::ZividCamState::kReady; }

  auto Capture(const sw_zivid_camera::ZividCaptureReq&,
               sw_zivid_camera::ZividFrameBuf&) -> sw_zivid_camera::ZividCaptureRes override {
    return {sw_zivid_camera::ZividCamErr::kOk, 4, 4, "ZVD-CANCEL", ""};
  }
};

class FastOrFaultSegmenter final : public sw_segmentation::IWrinkleSegmenter {
 public:
  explicit FastOrFaultSegmenter(sw_segmentation::SegErr err)
      : err_(err) {}
  auto Initialize() -> sw_segmentation::SegStatus override { return {}; }
  auto State() const noexcept -> sw_segmentation::SegState override { return sw_segmentation::SegState::kReady; }

  auto Segment(const sw_segmentation::NormalSnrView&,
               const sw_segmentation::SegParams&,
               sw_segmentation::MaskBuf&) -> sw_segmentation::SegStatus override {
    return {err_, err_ == sw_segmentation::SegErr::kOk ? "" : "fault"};
  }

  auto Shutdown() noexcept -> void override {}

 private:
  sw_segmentation::SegErr err_;
};

class GatePolisher final : public IPolishing {
 public:
  auto ComputeWaypoints(const PolishingReq&) -> PolishingRes override {
    WaitGate();
    return {PolishingErr::kOk, {CellWaypointPlan{"robot_1", {PolishingWaypoint{0U, ArmId::kArmL, WaypointPose{1.0, 2.0, 3.0, 0.0, 0.0, 0.0}, 100.0, true}}}}, {}, "gate"};
  }

  auto ComputeBlindSpotWaypoints(const SeatSpec&) -> PolishingRes override {
    WaitGate();
    return {PolishingErr::kOk, {CellWaypointPlan{"robot_1", {PolishingWaypoint{0U, ArmId::kArmL, WaypointPose{2.0, 3.0, 4.0, 0.0, 0.0, 0.0}, 100.0, true}}}}, {}, "blind_spot_gate"};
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

  bool block{false};

 private:
  void WaitGate() {
    if (!block) {
      return;
    }
    {
      std::lock_guard<std::mutex> lock(mtx);
      entered = true;
    }
    cv.notify_all();
    std::unique_lock<std::mutex> lock(mtx);
    cv.wait(lock, [this]() { return release; });
  }

  std::mutex mtx;
  std::condition_variable cv;
  bool entered{false};
  bool release{false};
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

  void DetachServer() {
    if (server_ != nullptr) {
      exec_.remove_node(server_);
      server_.reset();
    }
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

// test/p1-a/plan.md P1-A B8
TEST(RequestRouteCancelTest,
     CancelAfterSessionReturnClearsFlagAndSucceedsOnce) {
  auto polisher = std::make_shared<GatePolisher>();
  polisher->block = true;
  VisionSessionCfg scfg{4, 4, "/etc/plaif/lr110.yml", {}};
  scfg.cell_names = {"robot_1"};
  auto session = BuildVisionSessionWithDeps(scfg, std::make_shared<FastCamera>(), std::make_shared<FastOrFaultSegmenter>(sw_segmentation::SegErr::kOk), polisher, nullptr);
  auto server = std::make_shared<RequestRouteServer>(session, RequestRouteServerCfg{"/etc/plaif/pj_hyundai_steam", true, 5, 5, false, 1000, {"robot_1"}});
  auto client_node = std::make_shared<rclcpp::Node>("cancel_test_client_b8");
  auto client = rclcpp_action::create_client<RequestRoute>(client_node, kRequestRouteActionName);
  SpinHarness harness(server, client_node);
  ASSERT_TRUE(client->wait_for_action_server(std::chrono::seconds(5)));

  RequestRoute::Goal first{};
  first.seat.seat_id = "SEAT_B8_1";
  auto gf1 = client->async_send_goal(first);
  ASSERT_EQ(gf1.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  auto gh1 = gf1.get();
  ASSERT_NE(gh1, nullptr);

  polisher->WaitEntered();
  auto cf1 = client->async_cancel_goal(gh1);
  ASSERT_EQ(cf1.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  EXPECT_EQ(cf1.get()->return_code, action_msgs::srv::CancelGoal_Response::ERROR_NONE);
  polisher->Release();

  auto rf1 = client->async_get_result(gh1);
  ASSERT_EQ(rf1.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  const auto w1 = rf1.get();
  EXPECT_TRUE(w1.code == rclcpp_action::ResultCode::CANCELED || w1.code == rclcpp_action::ResultCode::SUCCEEDED);
  EXPECT_FALSE(server->RestartRequested());

  polisher->block = false;
  RequestRoute::Goal second{};
  second.seat.seat_id = "SEAT_B8_2";
  auto gf2 = client->async_send_goal(second);
  ASSERT_EQ(gf2.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  auto gh2 = gf2.get();
  ASSERT_NE(gh2, nullptr);
  auto rf2 = client->async_get_result(gh2);
  ASSERT_EQ(rf2.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  const auto w2 = rf2.get();
  EXPECT_EQ(w2.code, rclcpp_action::ResultCode::SUCCEEDED);
  EXPECT_EQ(w2.result->error_code, 0U);
  EXPECT_FALSE(server->RestartRequested());
}

// test/p1-a/plan.md P1-A B9
TEST(RequestRouteCancelTest,
     CancelDuringGpuFaultFallbackStillLatchesRestart) {
  auto polisher = std::make_shared<GatePolisher>();
  polisher->block = true;
  VisionSessionCfg scfg{4, 4, "/etc/plaif/lr110.yml", {}};
  scfg.cell_names = {"robot_1"};
  auto session = BuildVisionSessionWithDeps(scfg, std::make_shared<FastCamera>(), std::make_shared<FastOrFaultSegmenter>(sw_segmentation::SegErr::kGpuFault), polisher, nullptr);
  auto server = std::make_shared<RequestRouteServer>(session, RequestRouteServerCfg{"/etc/plaif/pj_hyundai_steam", false, 5, 5, false, 1000, {"robot_1"}});
  auto client_node = std::make_shared<rclcpp::Node>("cancel_test_client_b9");
  auto client = rclcpp_action::create_client<RequestRoute>(client_node, kRequestRouteActionName);
  SpinHarness harness(server, client_node);
  ASSERT_TRUE(client->wait_for_action_server(std::chrono::seconds(5)));

  RequestRoute::Goal goal{};
  goal.seat.seat_id = "SEAT_B9_FAULT";
  auto gf = client->async_send_goal(goal);
  ASSERT_EQ(gf.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  auto gh = gf.get();
  ASSERT_NE(gh, nullptr);

  polisher->WaitEntered();
  auto cf = client->async_cancel_goal(gh);
  ASSERT_EQ(cf.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  EXPECT_EQ(cf.get()->return_code, action_msgs::srv::CancelGoal_Response::ERROR_NONE);

  polisher->Release();
  auto rf = client->async_get_result(gh);
  ASSERT_EQ(rf.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  const auto wrapped = rf.get();
  EXPECT_EQ(wrapped.code, rclcpp_action::ResultCode::SUCCEEDED);
  EXPECT_EQ(wrapped.result->error_code, static_cast<std::uint8_t>(VisionAlarmCode::kGpuFaultFallback));
  EXPECT_TRUE(server->RestartRequested());

  RequestRoute::Goal after{};
  after.seat.seat_id = "SEAT_B9_AFTER";
  auto af = client->async_send_goal(after);
  ASSERT_EQ(af.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  EXPECT_EQ(af.get(), nullptr);
}

// test/p1-a/plan.md P1-A B10
TEST(RequestRouteCancelTest,
     CancelDeadlineFinalizesOnceAndBlocksNextGoal) {
  auto polisher = std::make_shared<GatePolisher>();
  polisher->block = true;
  VisionSessionCfg scfg{4, 4, "/etc/plaif/lr110.yml", {}};
  scfg.cell_names = {"robot_1"};
  auto session = BuildVisionSessionWithDeps(scfg, std::make_shared<FastCamera>(), std::make_shared<FastOrFaultSegmenter>(sw_segmentation::SegErr::kOk), polisher, nullptr);
  auto server = std::make_shared<RequestRouteServer>(session, RequestRouteServerCfg{"/etc/plaif/pj_hyundai_steam", false, 5, 5, false, 150, {"robot_1"}});
  auto client_node = std::make_shared<rclcpp::Node>("cancel_test_client_b10");
  auto client = rclcpp_action::create_client<RequestRoute>(client_node, kRequestRouteActionName);
  SpinHarness harness(server, client_node);
  ASSERT_TRUE(client->wait_for_action_server(std::chrono::seconds(5)));

  RequestRoute::Goal goal{};
  goal.seat.seat_id = "SEAT_B10_TIMEOUT";
  auto gf = client->async_send_goal(goal);
  ASSERT_EQ(gf.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  auto gh = gf.get();
  ASSERT_NE(gh, nullptr);

  polisher->WaitEntered();
  auto cf = client->async_cancel_goal(gh);
  ASSERT_EQ(cf.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  EXPECT_EQ(cf.get()->return_code, action_msgs::srv::CancelGoal_Response::ERROR_NONE);

  auto rf = client->async_get_result(gh);
  ASSERT_EQ(rf.wait_for(std::chrono::seconds(2)), std::future_status::ready);
  const auto wrapped = rf.get();
  EXPECT_EQ(wrapped.code, rclcpp_action::ResultCode::CANCELED);
  EXPECT_EQ(wrapped.result->error_code, static_cast<std::uint8_t>(VisionAlarmCode::kCanceled));
  ASSERT_EQ(wrapped.result->routes.size(), 1U);
  EXPECT_TRUE(ValidateWrinkleRouteJson(wrapped.result->routes[0].route_json).valid);
  EXPECT_TRUE(server->RestartRequested());

  RequestRoute::Goal next{};
  next.seat.seat_id = "SEAT_B10_NEXT";
  auto nf = client->async_send_goal(next);
  ASSERT_EQ(nf.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  EXPECT_EQ(nf.get(), nullptr);

  polisher->Release();
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  EXPECT_TRUE(server->RestartRequested());
  RequestRoute::Goal after_release{};
  after_release.seat.seat_id = "SEAT_B10_AFTER_REL";
  auto arf = client->async_send_goal(after_release);
  ASSERT_EQ(arf.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  EXPECT_EQ(arf.get(), nullptr);
}

// test/p1-a/plan.md P1-A B11
TEST(RequestRouteCancelTest,
     ShutdownBetweenAcceptAndExecuteResolvesGoal) {
  auto polisher = std::make_shared<GatePolisher>();
  polisher->block = true;
  VisionSessionCfg scfg{4, 4, "/etc/plaif/lr110.yml", {}};
  scfg.cell_names = {"robot_1"};
  auto session = BuildVisionSessionWithDeps(scfg, std::make_shared<FastCamera>(), std::make_shared<FastOrFaultSegmenter>(sw_segmentation::SegErr::kOk), polisher, nullptr);
  auto server = std::make_shared<RequestRouteServer>(session, RequestRouteServerCfg{"/etc/plaif/pj_hyundai_steam", false, 5, 5, false, 1000, {"robot_1"}});
  auto client_node = std::make_shared<rclcpp::Node>("cancel_test_client_b11");
  auto client = rclcpp_action::create_client<RequestRoute>(client_node, kRequestRouteActionName);
  SpinHarness harness(server, client_node);
  ASSERT_TRUE(client->wait_for_action_server(std::chrono::seconds(5)));
  RequestRoute::Goal goal{};
  goal.seat.seat_id = "SEAT_B11_SHUTDOWN";
  auto gf = client->async_send_goal(goal);
  ASSERT_EQ(gf.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  auto gh = gf.get();
  ASSERT_NE(gh, nullptr);
  polisher->WaitEntered();

  std::thread release_thread([polisher]() {
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    polisher->Release();
  });
  auto rf = client->async_get_result(gh);
  harness.DetachServer();
  server.reset();
  if (release_thread.joinable()) {
    release_thread.join();
  }
  ASSERT_EQ(rf.wait_for(std::chrono::seconds(2)), std::future_status::ready);
  const auto wrapped = rf.get();
  EXPECT_TRUE(wrapped.code == rclcpp_action::ResultCode::ABORTED || wrapped.code == rclcpp_action::ResultCode::CANCELED);
}

}
}
