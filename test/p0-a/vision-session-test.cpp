#include <gtest/gtest.h>
#include <plaif_logger/logger.h>
#include <plaif_vision_container/route-schema.h>
#include <plaif_vision_container/steam-vision-composition.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace plaif_vision_container {
namespace {

class FakeCamera final : public sw_zivid_camera::IZividCamera {
 public:
  auto Connect() -> sw_zivid_camera::ZividCamErr override { return sw_zivid_camera::ZividCamErr::kOk; }
  auto Disconnect() noexcept -> void override {}
  auto State() const noexcept -> sw_zivid_camera::ZividCamState override { return sw_zivid_camera::ZividCamState::kReady; }

  auto Capture(const sw_zivid_camera::ZividCaptureReq&,
               sw_zivid_camera::ZividFrameBuf& out_buf) -> sw_zivid_camera::ZividCaptureRes override {
    if (block_in_capture) {
      {
        std::lock_guard<std::mutex> lock(mtx);
        entered_capture = true;
      }
      cv.notify_all();
      std::unique_lock<std::mutex> lock(mtx);
      cv.wait(lock, [this]() { return release_capture; });
    }
    if (next_err != sw_zivid_camera::ZividCamErr::kOk) {
      return {next_err, 0, 0, "", "fake camera failure"};
    }
    if (out_buf.rgb_data != nullptr && out_buf.normal_xyz_data != nullptr && out_buf.snr_data != nullptr) {
      out_buf.rgb_data[0] = 77U;
      out_buf.normal_xyz_data[2] = 1.0F;
      out_buf.snr_data[0] = 20.0F;
    }
    return {sw_zivid_camera::ZividCamErr::kOk, width, height, "ZVD-SIM", ""};
  }

  void SignalRelease() {
    {
      std::lock_guard<std::mutex> lock(mtx);
      release_capture = true;
    }
    cv.notify_all();
  }

  void WaitUntilEntered() {
    std::unique_lock<std::mutex> lock(mtx);
    cv.wait(lock, [this]() { return entered_capture; });
  }

  int width{4};
  int height{4};
  sw_zivid_camera::ZividCamErr next_err{sw_zivid_camera::ZividCamErr::kOk};
  bool block_in_capture{false};

 private:
  std::mutex mtx;
  std::condition_variable cv;
  bool entered_capture{false};
  bool release_capture{false};
};

class FakeSegmenter final : public sw_segmentation::IWrinkleSegmenter {
 public:
  auto Initialize() -> sw_segmentation::SegStatus override { return {}; }
  auto State() const noexcept -> sw_segmentation::SegState override { return sw_segmentation::SegState::kReady; }

  auto Segment(const sw_segmentation::NormalSnrView& in,
               const sw_segmentation::SegParams&,
               sw_segmentation::MaskBuf& out) -> sw_segmentation::SegStatus override {
    if (next_err != sw_segmentation::SegErr::kOk) {
      return {next_err, "fake segmenter failure"};
    }
    if (out.data != nullptr && in.width > 0 && in.height > 0) {
      out.data[0] = 255U;
    }
    return {};
  }

  auto Shutdown() noexcept -> void override {}

  sw_segmentation::SegErr next_err{sw_segmentation::SegErr::kOk};
};

class FakePolisher final : public IPolishing {
 public:
  auto ComputeWaypoints(const PolishingReq& req) -> PolishingRes override {
    ++polish_calls;
    last_seat_id = req.seat.seat_id;
    return next_polish_res;
  }

  auto ComputeBlindSpotWaypoints(const SeatSpec& seat) -> PolishingRes override {
    ++fallback_calls;
    last_seat_id = seat.seat_id;
    return next_fallback_res;
  }

  int polish_calls{0};
  int fallback_calls{0};
  std::string last_seat_id;
  PolishingRes next_polish_res{PolishingErr::kOk, {CellWaypointPlan{"robot_1", {PolishingWaypoint{0U, ArmId::kArmL, WaypointPose{10.0, 20.0, 30.0, 0.0, 0.0, 0.0}, 100.0, true}}}}, {}, ""};
  PolishingRes next_fallback_res{PolishingErr::kOk, {CellWaypointPlan{"robot_2", {PolishingWaypoint{0U, ArmId::kArmR, WaypointPose{50.0, -20.0, 40.0, 0.0, 0.0, 0.0}, 80.0, true}}}}, {}, ""};
};

class RecordingArtifactWriter final : public IArtifactWriter {
 public:
  auto WriteSeatArtifacts(const ArtifactBundleView& bundle) -> bool override {
    ++write_calls;
    last_seat_id = bundle.seat_id;
    return ok;
  }

  int write_calls{0};
  std::string last_seat_id;
  bool ok{true};
};

class RecordingStageReporter final : public IStageReporter {
 public:
  auto OnStageStarted(const std::string& seat_id,
                      const VisionStageProgress& progress) -> void override {
    std::lock_guard<std::mutex> lock(mtx);
    seat_ids.push_back(seat_id);
    stages.push_back(progress.stage);
    stage_keys.emplace_back(progress.stage_key);
    stage_labels.emplace_back(progress.stage_label);
  }

  std::mutex mtx;
  std::vector<std::string> seat_ids;
  std::vector<VisionStage> stages;
  std::vector<std::string> stage_keys;
  std::vector<std::string> stage_labels;
};

// test/p0-a/plan.md P0-A A1
TEST(VisionSessionTest,
     ExecutesCaptureSegmentPolishAndArtifactStagesInOrder) {
  auto cam = std::make_shared<FakeCamera>();
  auto seg = std::make_shared<FakeSegmenter>();
  auto polisher = std::make_shared<FakePolisher>();
  auto writer = std::make_shared<RecordingArtifactWriter>();
  RecordingStageReporter reporter{};

  VisionSessionCfg cfg{4, 4, "/etc/plaif/lr110.yml", {}};
  cfg.cell_names = {"robot_1"};
  auto session = BuildVisionSessionWithDeps(cfg, cam, seg, polisher, writer);

  const auto outcome = session->ExecuteGoal(SeatSpec{"SEAT000000001", 1U, 1U, 1U, 1U}, reporter);
  EXPECT_EQ(outcome.error_code, 0U);
  EXPECT_FALSE(outcome.restart_container);
  ASSERT_EQ(outcome.routes.size(), 1U);
  EXPECT_EQ(outcome.routes[0].cell, "robot_1");
  EXPECT_TRUE(ValidateWrinkleRouteJson(outcome.routes[0].route_json).valid);
  EXPECT_NE(outcome.routes[0].route_json.find("\"leftMove\""), std::string::npos);
  EXPECT_NE(outcome.routes[0].route_json.find("\"rightMove\""), std::string::npos);
  EXPECT_NE(outcome.routes[0].route_json.find("\"leftSteam\""), std::string::npos);
  EXPECT_NE(outcome.routes[0].route_json.find("\"rightSteam\""), std::string::npos);
  EXPECT_EQ(polisher->polish_calls, 1);
  EXPECT_EQ(writer->write_calls, 1);
  EXPECT_EQ(writer->last_seat_id, "SEAT000000001");
  ASSERT_EQ(reporter.stages.size(), 3U);
  EXPECT_EQ(reporter.stages[0], VisionStage::kCapture);
  EXPECT_EQ(reporter.stages[1], VisionStage::kWrinkleDetect);
  EXPECT_EQ(reporter.stages[2], VisionStage::kRouteCalc);
  EXPECT_EQ(reporter.stage_keys, (std::vector<std::string>{"capture", "segmentation", "polishing"}));
  EXPECT_EQ(reporter.stage_labels, (std::vector<std::string>{"촬영", "주름 검출", "경로 계산"}));
}

// test/p0-a/plan.md P0-A A2
TEST(VisionSessionTest,
     RejectsConcurrentRequestWhileSessionBusy) {
  auto cam = std::make_shared<FakeCamera>();
  cam->block_in_capture = true;
  auto seg = std::make_shared<FakeSegmenter>();
  auto polisher = std::make_shared<FakePolisher>();
  auto writer = std::make_shared<RecordingArtifactWriter>();
  RecordingStageReporter first_reporter{};
  RecordingStageReporter second_reporter{};

  VisionSessionCfg cfg{4, 4, "/etc/plaif/lr110.yml", {}};
  auto session = BuildVisionSessionWithDeps(cfg, cam, seg, polisher, writer);

  auto first_future = std::async(std::launch::async, [&session, &first_reporter]() { return session->ExecuteGoal(SeatSpec{"SEAT1", 1U, 1U, 1U, 1U}, first_reporter); });
  cam->WaitUntilEntered();

  const auto second = session->ExecuteGoal(SeatSpec{"SEAT2", 1U, 1U, 1U, 1U}, second_reporter);
  EXPECT_TRUE(second.rejected_busy);
  EXPECT_EQ(second.error_code, static_cast<std::uint8_t>(VisionAlarmCode::kBusyRejected));
  EXPECT_TRUE(second_reporter.stages.empty());

  cam->SignalRelease();
  const auto first = first_future.get();
  EXPECT_EQ(first.error_code, 0U);
}

// test/p0-a/plan.md P0-A A3
TEST(VisionSessionTest,
     EmitsBlindSpotWaypointsAndLatchesRestartOnGpuFault) {
  auto cam = std::make_shared<FakeCamera>();
  auto seg = std::make_shared<FakeSegmenter>();
  seg->next_err = sw_segmentation::SegErr::kGpuFault;
  auto polisher = std::make_shared<FakePolisher>();
  auto writer = std::make_shared<RecordingArtifactWriter>();
  RecordingStageReporter reporter{};

  VisionSessionCfg cfg{4, 4, "/etc/plaif/lr110.yml", {}};
  cfg.cell_names = {"robot_2"};
  auto session = BuildVisionSessionWithDeps(cfg, cam, seg, polisher, writer);

  const auto outcome = session->ExecuteGoal(SeatSpec{"SEATGPUFAIL01", 1U, 1U, 1U, 1U}, reporter);
  EXPECT_EQ(outcome.error_code, static_cast<std::uint8_t>(VisionAlarmCode::kGpuFaultFallback));
  EXPECT_TRUE(outcome.restart_container);
  EXPECT_EQ(outcome.fault_location, "segmentation");
  EXPECT_EQ(polisher->fallback_calls, 1);
  EXPECT_EQ(polisher->polish_calls, 0);
  ASSERT_EQ(outcome.routes.size(), 1U);
  EXPECT_EQ(outcome.routes[0].cell, "robot_2");
  EXPECT_TRUE(ValidateWrinkleRouteJson(outcome.routes[0].route_json).valid);
  EXPECT_NE(outcome.routes[0].route_json.find("blind_spot_waypoints"), std::string::npos);
  EXPECT_EQ(session->State(), VisionSessionState::kFaultRestartPending);
  ASSERT_EQ(reporter.stages.size(), 3U);
  EXPECT_EQ(reporter.stages[0], VisionStage::kCapture);
  EXPECT_EQ(reporter.stages[1], VisionStage::kWrinkleDetect);
  EXPECT_EQ(reporter.stages[2], VisionStage::kRouteCalc);
}

// test/p0-a/plan.md P0-A A4
TEST(VisionSessionTest,
     EmitsEmptyPhaseEntryForCellsWithEmptyWaypoints) {
  auto cam = std::make_shared<FakeCamera>();
  auto seg = std::make_shared<FakeSegmenter>();
  auto polisher = std::make_shared<FakePolisher>();
  polisher->next_polish_res = {
      PolishingErr::kOk, {CellWaypointPlan{"robot_1", {PolishingWaypoint{0U, ArmId::kArmL, WaypointPose{1.0, 2.0, 3.0, 0.0, 0.0, 0.0}, 100.0, true}}}, CellWaypointPlan{"robot_2", {}}}, {}, ""};
  auto writer = std::make_shared<RecordingArtifactWriter>();
  RecordingStageReporter reporter{};

  VisionSessionCfg cfg{4, 4, "/etc/plaif/lr110.yml", {}};
  auto session = BuildVisionSessionWithDeps(cfg, cam, seg, polisher, writer);

  const auto outcome = session->ExecuteGoal(SeatSpec{"SEATEMPTY0001", 1U, 1U, 1U, 1U}, reporter);
  EXPECT_EQ(outcome.error_code, 0U);
  ASSERT_EQ(outcome.routes.size(), 2U);
  EXPECT_EQ(outcome.routes[0].cell, "robot_1");
  EXPECT_TRUE(ValidateWrinkleRouteJson(outcome.routes[0].route_json).valid);
  EXPECT_EQ(outcome.routes[1].cell, "robot_2");
  EXPECT_TRUE(ValidateWrinkleRouteJson(outcome.routes[1].route_json).valid);
  EXPECT_NE(outcome.routes[1].route_json.find("\"leftMove\":[]"), std::string::npos);
  EXPECT_NE(outcome.routes[1].route_json.find("\"rightMove\":[]"), std::string::npos);
}

// test/p0-a/plan.md P0-A A5
TEST(VisionSessionTest,
     StubSessionLogsFullProcessInputAndOutputViaPlaifLogger) {
  const auto log_root = std::filesystem::temp_directory_path() / "plaif_vision_container_test_logs";
  std::filesystem::remove_all(log_root);
  setenv("PLAIF_LOG_DIR", log_root.c_str(), 1);
  auto logger = plaif::logger::Configure("vision_session_test");

  SteamVisionConfig cfg{};
  cfg.session = VisionSessionCfg{4, 4, "/etc/plaif/pj_hyundai_steam/camera/2_plus_lr110.yml", {}};
  cfg.camera.default_settings_yml = cfg.session.settings_yml_path;
  cfg.use_logging_stubs = true;
  auto session = BuildSteamVisionSession(cfg);
  RecordingStageReporter reporter{};

  const auto outcome = session->ExecuteGoal(SeatSpec{"SEAT20261217A", 1U, 1U, 1U, 2U}, reporter);
  EXPECT_EQ(outcome.error_code, 0U);
  EXPECT_FALSE(outcome.restart_container);
  ASSERT_EQ(outcome.routes.size(), 2U);
  EXPECT_EQ(outcome.routes[0].cell, "robot_1");
  EXPECT_EQ(outcome.routes[1].cell, "robot_2");
  EXPECT_TRUE(ValidateWrinkleRouteJson(outcome.routes[0].route_json).valid);
  EXPECT_NE(outcome.routes[0].route_json.find("\"leftMove\""), std::string::npos);
  ASSERT_EQ(reporter.stages.size(), 3U);
  EXPECT_EQ(reporter.stages[0], VisionStage::kCapture);
  EXPECT_EQ(reporter.stages[1], VisionStage::kWrinkleDetect);
  EXPECT_EQ(reporter.stages[2], VisionStage::kRouteCalc);
  logger->flush();

  const auto log_file = plaif::logger::CurrentLogDirectory() / "vision_session_test.log";
  std::ifstream ifs(log_file);
  ASSERT_TRUE(ifs.is_open());
  std::ostringstream ss;
  ss << ifs.rdbuf();
  const std::string log_text = ss.str();
  EXPECT_NE(log_text.find("[VisionSession Input]"), std::string::npos);
  EXPECT_NE(log_text.find("[VisionSession Progress]"), std::string::npos);
  EXPECT_NE(log_text.find("zivid stub capture input"), std::string::npos);
  EXPECT_NE(log_text.find("segmentation stub segment input"), std::string::npos);
  EXPECT_NE(log_text.find("polishing stub input"), std::string::npos);
  EXPECT_NE(log_text.find("artifact stub output input"), std::string::npos);
  EXPECT_NE(log_text.find("_overlay.jpeg"), std::string::npos);
  EXPECT_NE(log_text.find("[VisionSession Output]"), std::string::npos);
}

// test/p0-a/plan.md P0-A A6
TEST(VisionSessionTest,
     LoadsRobotCellsFromCellsYamlConfig) {
  const auto cfg_root = std::filesystem::temp_directory_path() / "plaif_vision_cfg_test";
  std::filesystem::remove_all(cfg_root);
  std::filesystem::create_directories(cfg_root / "common");
  {
    std::ofstream ofs(cfg_root / "common" / "cells.yaml");
    ofs << "cells:\n"
        << "  camera:  { kind: camera, reader: 1 }\n"
        << "  robot_1: { kind: robot,  reader: 2 }\n"
        << "  robot_2: { kind: robot,  reader: 3 }\n"
        << "  robot_3: { kind: robot,  reader: 4 }\n";
  }
  const auto cells = LoadRobotCellsFromConfigDir(cfg_root.string(), {"fallback_1"});
  ASSERT_EQ(cells.size(), 3U);
  EXPECT_EQ(cells[0], "robot_1");
  EXPECT_EQ(cells[1], "robot_2");
  EXPECT_EQ(cells[2], "robot_3");
}

}
}
