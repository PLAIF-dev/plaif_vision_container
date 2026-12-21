#include <gtest/gtest.h>
#include <plaif_logger/logger.h>
#include <plaif_vision_container/request-route-server.h>
#include <plaif_vision_container/vision-session.h>

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <nlohmann/json.hpp>
#include <rclcpp/rclcpp.hpp>
#include <set>
#include <string>
#include <vector>

#include "domain/waypoint-route-serializer.h"
#include "infra/disk-artifact-writer.h"
#include "infra/wrinkle-mask-polishing.h"

namespace plaif_vision_container {
namespace {

class RecordingStageReporter final : public IStageReporter {
 public:
  auto OnStageStarted(const std::string&,
                      const VisionStageProgress& progress) -> void override {
    stages.push_back(progress.stage);
  }

  std::vector<VisionStage> stages;
};

class CancellingCamera final : public sw_zivid_camera::IZividCamera {
 public:
  auto Connect() -> sw_zivid_camera::ZividCamErr override { return sw_zivid_camera::ZividCamErr::kOk; }
  auto Disconnect() noexcept -> void override {}
  auto State() const noexcept -> sw_zivid_camera::ZividCamState override { return sw_zivid_camera::ZividCamState::kReady; }

  auto Capture(const sw_zivid_camera::ZividCaptureReq&,
               sw_zivid_camera::ZividFrameBuf&) -> sw_zivid_camera::ZividCaptureRes override {
    if (auto session = session_ref.lock()) {
      session->RequestCancel();
    }
    if (next_err != sw_zivid_camera::ZividCamErr::kOk) {
      return {next_err, 0, 0, "", "simulated cuda fault"};
    }
    return {sw_zivid_camera::ZividCamErr::kOk, 4, 4, "ZVD-SIM", ""};
  }

  std::weak_ptr<VisionSession> session_ref;
  sw_zivid_camera::ZividCamErr next_err{sw_zivid_camera::ZividCamErr::kOk};
};

class PassThroughSegmenter final : public sw_segmentation::IWrinkleSegmenter {
 public:
  auto Initialize() -> sw_segmentation::SegStatus override { return {}; }
  auto State() const noexcept -> sw_segmentation::SegState override { return sw_segmentation::SegState::kReady; }
  auto Segment(const sw_segmentation::NormalSnrView&,
               const sw_segmentation::SegParams&,
               sw_segmentation::MaskBuf& out) -> sw_segmentation::SegStatus override {
    if (out.data != nullptr && out.bytes > 0U) {
      out.data[0] = 255U;
    }
    return {};
  }
  auto Shutdown() noexcept -> void override {}
};

class SimplePolisher final : public IPolishing {
 public:
  auto ComputeWaypoints(const PolishingReq&) -> PolishingRes override { return {PolishingErr::kOk, {}, {}, ""}; }
  auto ComputeBlindSpotWaypoints(const SeatSpec&) -> PolishingRes override {
    return {PolishingErr::kOk, {CellWaypointPlan{"robot_1", {PolishingWaypoint{0U, ArmId::kArmL, WaypointPose{50.0, 0.0, 200.0, 180.0, 0.0, 0.0}, 100.0, true}}}}, {}, "fallback"};
  }
};

// test/p1-a/plan.md P1-A B1
TEST(WrinkleRouterSerializerTest,
     SerializesFourColumnsWithSyncWaitAndStudioUnits) {
  const SeatSpec seat{"SEAT_V1_001", 1U, 1U, 1U, 2U};
  const std::vector<std::string> cells{"robot_1", "robot_2"};
  const std::vector<CellWaypointPlan> plans{
      CellWaypointPlan{"robot_1",
                       {
                           PolishingWaypoint{0U, ArmId::kArmL, WaypointPose{100.0, -50.0, 220.0, 180.0, 0.0, 90.0}, 120.0, true},
                           PolishingWaypoint{1U, ArmId::kArmR, WaypointPose{200.0, 50.0, 220.0, 0.0, 90.0, 0.0}, 150.0, false},
                       }},
  };

  const auto res = SerializeCellWaypointPlans(seat, cells, plans, "wrinkle_waypoints", kDefaultMaxRouteBytes);
  ASSERT_EQ(res.err, VisionAlarmCode::kOk);
  ASSERT_EQ(res.routes.size(), 2U);
  EXPECT_EQ(res.routes[0].cell, "robot_1");
  EXPECT_EQ(res.routes[1].cell, "robot_2");

  const auto j1 = nlohmann::json::parse(res.routes[0].route_json);
  ASSERT_TRUE(j1.contains("columns"));
  ASSERT_EQ(j1["columns"].size(), 4U);

  std::set<std::string> col_ids;
  bool found_sync = false;
  bool found_dio_on = false;
  bool found_dio_off = false;
  bool found_move = false;
  for (const auto& col : j1["columns"]) {
    col_ids.insert(col["id"].get<std::string>());
    for (const auto& blk : col["blocks"]) {
      const std::string t = blk["type"].get<std::string>();
      if (t == "syncWait") {
        found_sync = true;
      } else if (t == "dioWrite") {
        if (blk["value"].get<bool>()) {
          found_dio_on = true;
        } else {
          found_dio_off = true;
        }
      } else if (t == "movePose" && blk["step"].get<std::uint32_t>() == 0U) {
        found_move = true;
        const auto& p = blk["poseMetersRad"];
        EXPECT_NEAR(p[0].get<double>(), 0.1, 1e-9);
        EXPECT_NEAR(p[1].get<double>(), -0.05, 1e-9);
        EXPECT_NEAR(p[2].get<double>(), 0.22, 1e-9);
        EXPECT_NEAR(p[3].get<double>(), M_PI, 1e-9);
        EXPECT_NEAR(p[5].get<double>(), M_PI / 2.0, 1e-9);
        EXPECT_NEAR(blk["speedMps"].get<double>(), 0.12, 1e-9);
      }
    }
  }
  EXPECT_EQ(col_ids, (std::set<std::string>{"leftMove", "rightMove", "leftSteam", "rightSteam"}));
  EXPECT_TRUE(found_sync);
  EXPECT_TRUE(found_dio_on);
  EXPECT_TRUE(found_dio_off);
  EXPECT_TRUE(found_move);

  const auto j2 = nlohmann::json::parse(res.routes[1].route_json);
  ASSERT_EQ(j2["columns"].size(), 4U);
  for (const auto& col : j2["columns"]) {
    EXPECT_TRUE(col["blocks"].empty());
  }
}

// test/p1-a/plan.md P1-A B2
TEST(WrinkleRouterSerializerTest,
     RejectsForbiddenFlowFieldsDisallowedBlocksAndReservedSeparator) {
  const std::string forbidden_next = R"({"nextId":"x","columns":[{"id":"leftMove","blocks":[]},{"id":"rightMove","blocks":[]},{"id":"leftSteam","blocks":[]},{"id":"rightSteam","blocks":[]}]})";
  EXPECT_FALSE(ValidatePhaseJson(forbidden_next).ok);

  const std::string socket_blk =
      R"({"columns":[{"id":"leftMove","blocks":[{"id":"b1","type":"Socket"}]},{"id":"rightMove","blocks":[]},{"id":"leftSteam","blocks":[]},{"id":"rightSteam","blocks":[]}]})";
  EXPECT_FALSE(ValidatePhaseJson(socket_blk).ok);

  const std::string dyn_blk =
      R"({"columns":[{"id":"leftMove","blocks":[{"id":"b1","type":"DynamicPhase"}]},{"id":"rightMove","blocks":[]},{"id":"leftSteam","blocks":[]},{"id":"rightSteam","blocks":[]}]})";
  EXPECT_FALSE(ValidatePhaseJson(dyn_blk).ok);

  const std::string reserved_sep =
      R"({"columns":[{"id":"leftMove","blocks":[{"id":"a::b","type":"dioWrite","value":true}]},{"id":"rightMove","blocks":[]},{"id":"leftSteam","blocks":[]},{"id":"rightSteam","blocks":[]}]})";
  EXPECT_FALSE(ValidatePhaseJson(reserved_sep).ok);

  const std::string dup_id =
      R"({"columns":[{"id":"leftMove","blocks":[]},{"id":"rightMove","blocks":[]},{"id":"leftSteam","blocks":[{"id":"d1","type":"dioWrite","channel":"lSteam","value":true},{"id":"d1","type":"dioWrite","channel":"lSteam","value":false}]},{"id":"rightSteam","blocks":[]}]})";
  const auto dup_res = ValidatePhaseJson(dup_id);
  EXPECT_FALSE(dup_res.ok);
  EXPECT_NE(dup_res.detail.find("duplicate"), std::string::npos);

  const std::string unpaired_sync =
      R"({"columns":[{"id":"leftMove","blocks":[{"id":"s1","type":"syncWait","syncKey":"only_one"}]},{"id":"rightMove","blocks":[]},{"id":"leftSteam","blocks":[]},{"id":"rightSteam","blocks":[]}]})";
  EXPECT_FALSE(ValidatePhaseJson(unpaired_sync).ok);

  const std::string wrong_col =
      R"({"columns":[{"id":"leftMove","blocks":[]},{"id":"rightMove","blocks":[]},{"id":"leftSteam","blocks":[{"id":"m1","type":"movePose","poseMetersRad":[0,0,0,0,0,0],"speedMps":0.1}]},{"id":"rightSteam","blocks":[]}]})";
  EXPECT_FALSE(ValidatePhaseJson(wrong_col).ok);
}

// test/p1-a/plan.md P1-A B3
TEST(WrinkleRouterSerializerTest,
     RejectsRouteExceedingMaxMessageBytes) {
  const SeatSpec seat{"SEAT_BIG", 1U, 1U, 1U, 1U};
  const std::vector<CellWaypointPlan> plans{
      CellWaypointPlan{"robot_1", {PolishingWaypoint{0U, ArmId::kArmL, WaypointPose{10.0, 20.0, 30.0, 0.0, 0.0, 0.0}, 100.0, true}}},
      CellWaypointPlan{"robot_2", {}},
  };
  const auto res = SerializeCellWaypointPlans(seat, {"robot_1", "robot_2"}, plans, "wrinkle_waypoints", 220U);
  EXPECT_EQ(res.err, VisionAlarmCode::kRouteSizeExceeded);
  ASSERT_EQ(res.routes.size(), 2U);
  EXPECT_EQ(res.routes[0].cell, "robot_1");
  EXPECT_EQ(res.routes[1].cell, "robot_2");
  const auto j1 = nlohmann::json::parse(res.routes[0].route_json);
  for (const auto& col : j1["columns"]) {
    EXPECT_TRUE(col["blocks"].empty());
  }
  EXPECT_TRUE(ValidatePhaseJson(res.routes[1].route_json, 220U).ok);
}

// test/p1-a/plan.md P1-A B4
TEST(VisionAlarmMapTest,
     MapsAllVisionAlarmCodesToAlarmYamlRangeAndKeys) {
  EXPECT_EQ(DescribeVisionAlarm(VisionAlarmCode::kOk).alarm_code, 0U);
  std::set<std::uint16_t> seen_codes;
  std::set<std::string> seen_keys;
  for (std::uint8_t raw = 1U; raw <= 10U; ++raw) {
    const auto info = DescribeVisionAlarm(static_cast<VisionAlarmCode>(raw));
    EXPECT_GE(info.alarm_code, 2611U);
    EXPECT_LE(info.alarm_code, 2620U);
    EXPECT_NE(std::string(info.key), "");
    EXPECT_NE(std::string(info.name), "");
    EXPECT_TRUE(seen_codes.insert(info.alarm_code).second);
    EXPECT_TRUE(seen_keys.insert(info.key).second);
  }
}

// test/p1-a/plan.md P1-A B5
TEST(DiskArtifactWriterTest,
     WritesRawPngOverlayJpegSanitizesSeatIdAndPrunesExpired) {
  const auto root = std::filesystem::temp_directory_path() / "plaif_vision_artifact_test";
  std::filesystem::remove_all(root);
  const auto expired_pics = root / "20.01" / "200101" / "pictures";
  std::filesystem::create_directories(expired_pics);
  const auto expired_overlay = expired_pics / "OLD_overlay.jpeg";
  const auto expired_raw = expired_pics / "OLD_raw.png";
  {
    std::ofstream(expired_overlay) << "old";
    std::ofstream(expired_raw) << "old";
  }

  setenv("PLAIF_LOG_DIR", root.c_str(), 1);
  auto logger = plaif::logger::Configure("artifact_writer_test", 180);
  ASSERT_NE(logger, nullptr);

  constexpr int kW = 16;
  constexpr int kH = 12;
  std::vector<std::uint8_t> rgb(kW * kH * 3, 120U);
  std::vector<std::uint8_t> mask(kW * kH, 0U);
  mask[5 * kW + 5] = 255U;
  std::vector<OverlayMark> marks{OverlayMark{5, 5, true}};

  DiskArtifactWriter writer("", 180);
  EXPECT_FALSE(writer.WriteSeatArtifacts(ArtifactBundleView{"..", rgb.data(), rgb.size(), mask.data(), mask.size(), kW, kH, &marks}));
  ASSERT_TRUE(writer.WriteSeatArtifacts(ArtifactBundleView{"SEAT/01:A", rgb.data(), rgb.size(), mask.data(), mask.size(), kW, kH, &marks}));

  const auto pics_dir = plaif::logger::CurrentLogDirectory() / "pictures";
  const auto raw_path = pics_dir / "SEAT_01_A_raw.png";
  const auto overlay_path = pics_dir / "SEAT_01_A_overlay.jpeg";
  ASSERT_TRUE(std::filesystem::exists(raw_path));
  ASSERT_TRUE(std::filesystem::exists(overlay_path));

  std::ifstream png_in(raw_path, std::ios::binary);
  unsigned char png_sig[4]{};
  png_in.read(reinterpret_cast<char*>(png_sig), 4);
  EXPECT_EQ(png_sig[0], 0x89U);
  EXPECT_EQ(png_sig[1], 'P');
  EXPECT_EQ(png_sig[2], 'N');
  EXPECT_EQ(png_sig[3], 'G');

  std::ifstream jpg_in(overlay_path, std::ios::binary);
  unsigned char jpg_sig[2]{};
  jpg_in.read(reinterpret_cast<char*>(jpg_sig), 2);
  EXPECT_EQ(jpg_sig[0], 0xFFU);
  EXPECT_EQ(jpg_sig[1], 0xD8U);

  EXPECT_FALSE(std::filesystem::exists(expired_overlay));
  EXPECT_FALSE(std::filesystem::exists(expired_raw));
}

// test/p1-a/plan.md P1-A B6
TEST(WrinkleMaskPolishingTest,
     GeneratesDynamicScanlineWaypointsAndPreliminaryFallback) {
  WrinkleMaskPolishingCfg cfg{};
  cfg.cell_names = {"robot_1", "robot_2"};
  cfg.preliminary_coverage_threshold = 0.05;
  cfg.scanline_step_px = 4.0;
  WrinkleMaskPolishing planner(cfg);

  constexpr int kW = 16;
  constexpr int kH = 16;
  std::vector<std::uint8_t> wrinkled_mask(kW * kH, 0U);
  for (int v = 0; v < kH; ++v) {
    for (int u = 0; u < 6; ++u) {
      wrinkled_mask[v * kW + u] = 255U;
    }
  }
  const auto dyn_res = planner.ComputeWaypoints(PolishingReq{SeatSpec{"SEAT_DYN", 1U, 1U, 1U, 1U}, WrinkleMaskView{wrinkled_mask.data(), kW, kH, kW}});
  ASSERT_EQ(dyn_res.err, PolishingErr::kOk);
  EXPECT_EQ(dyn_res.detail, "dynamic_wrinkle_mask");
  ASSERT_EQ(dyn_res.cell_plans.size(), 2U);
  EXPECT_FALSE(dyn_res.cell_plans[0].waypoints.empty());
  EXPECT_TRUE(dyn_res.cell_plans[1].waypoints.empty());
  EXPECT_FALSE(dyn_res.overlay_marks.empty());

  std::vector<std::uint8_t> empty_mask(kW * kH, 0U);
  const auto pre_res = planner.ComputeWaypoints(PolishingReq{SeatSpec{"SEAT_PRE", 1U, 1U, 1U, 1U}, WrinkleMaskView{empty_mask.data(), kW, kH, kW}});
  ASSERT_EQ(pre_res.err, PolishingErr::kOk);
  EXPECT_EQ(pre_res.detail, "preliminary_sweep_fallback");
  ASSERT_EQ(pre_res.cell_plans.size(), 2U);
  EXPECT_FALSE(pre_res.cell_plans[0].waypoints.empty());
  EXPECT_FALSE(pre_res.cell_plans[1].waypoints.empty());

  const auto fb_res = planner.ComputeBlindSpotWaypoints(SeatSpec{"SEAT_FB", 1U, 1U, 1U, 1U});
  ASSERT_EQ(fb_res.err, PolishingErr::kOk);
  ASSERT_EQ(fb_res.cell_plans.size(), 2U);
  ASSERT_EQ(fb_res.cell_plans[0].waypoints.size(), 1U);
  ASSERT_EQ(fb_res.cell_plans[1].waypoints.size(), 1U);
  EXPECT_DOUBLE_EQ(fb_res.cell_plans[0].waypoints[0].tcp_pose.x_mm, 50.0);
  EXPECT_DOUBLE_EQ(fb_res.cell_plans[1].waypoints[0].tcp_pose.x_mm, 50.0);
}

// test/p1-a/plan.md P1-A B7
TEST(VisionSessionCancelTest,
     CancelsCooperativelyAndKeepsGpuFaultLatchPriority) {
  auto cam_ok = std::make_shared<CancellingCamera>();
  auto seg = std::make_shared<PassThroughSegmenter>();
  auto polisher = std::make_shared<SimplePolisher>();
  auto session_ok = BuildVisionSessionWithDeps(VisionSessionCfg{4, 4, "/etc/plaif/lr110.yml", {}}, cam_ok, seg, polisher, nullptr);
  cam_ok->session_ref = session_ok;

  RecordingStageReporter rep0{};
  session_ok->RequestCancel();
  const auto pre_cancel_out = session_ok->ExecuteGoal(SeatSpec{"SEAT_PRE_CANCEL", 1U, 1U, 1U, 1U}, rep0);
  EXPECT_TRUE(pre_cancel_out.cancelled);
  EXPECT_EQ(pre_cancel_out.error_code, static_cast<std::uint8_t>(VisionAlarmCode::kCancelled));
  EXPECT_EQ(session_ok->State(), VisionSessionState::kIdle);

  RecordingStageReporter rep1{};
  const auto cancel_out = session_ok->ExecuteGoal(SeatSpec{"SEAT_CANCEL", 1U, 1U, 1U, 1U}, rep1);
  EXPECT_TRUE(cancel_out.cancelled);
  EXPECT_EQ(cancel_out.error_code, static_cast<std::uint8_t>(VisionAlarmCode::kCancelled));
  EXPECT_EQ(session_ok->State(), VisionSessionState::kIdle);

  auto cam_fault = std::make_shared<CancellingCamera>();
  cam_fault->next_err = sw_zivid_camera::ZividCamErr::kCudaFault;
  auto session_fault = BuildVisionSessionWithDeps(VisionSessionCfg{4, 4, "/etc/plaif/lr110.yml", {}}, cam_fault, seg, polisher, nullptr);
  cam_fault->session_ref = session_fault;

  RecordingStageReporter rep2{};
  const auto fault_out = session_fault->ExecuteGoal(SeatSpec{"SEAT_RACE_FAULT", 1U, 1U, 1U, 1U}, rep2);
  EXPECT_TRUE(fault_out.restart_container);
  EXPECT_EQ(fault_out.error_code, static_cast<std::uint8_t>(VisionAlarmCode::kGpuFaultFallback));
  EXPECT_EQ(session_fault->State(), VisionSessionState::kFaultRestartPending);
}

// test/p1-a/plan.md P1-A B8
TEST(RequestRouteConfigTest,
     DeclaresAndValidatesRos2NodeParameters) {
  if (!rclcpp::ok()) {
    rclcpp::init(0, nullptr);
  }
  rclcpp::NodeOptions opts{};
  opts.parameter_overrides({
      rclcpp::Parameter("config_dir", "/tmp/custom_steam_cfg"),
      rclcpp::Parameter("use_logging_stubs", false),
      rclcpp::Parameter("frame_width", static_cast<std::int64_t>(-10)),
      rclcpp::Parameter("cancel_deadline_ms", static_cast<std::int64_t>(2500)),
      rclcpp::Parameter("max_route_bytes", static_cast<std::int64_t>(99999999)),
      rclcpp::Parameter("preliminary_coverage_threshold", 2.5),
      rclcpp::Parameter("scanline_step_px", 0.0),
  });
  auto node = std::make_shared<rclcpp::Node>("vision_param_test_node", opts);
  const auto cfg = DeclareAndLoadSteamVisionConfig(*node, "/etc/plaif/default");
  EXPECT_EQ(cfg.config_dir, "/tmp/custom_steam_cfg");
  EXPECT_FALSE(cfg.use_logging_stubs);
  EXPECT_EQ(cfg.session.frame_width, 2448);
  EXPECT_EQ(cfg.cancel_deadline_ms, 2500);
  EXPECT_EQ(cfg.max_route_bytes, kDefaultMaxRouteBytes);
  EXPECT_DOUBLE_EQ(cfg.preliminary_coverage_threshold, 0.005);
  EXPECT_DOUBLE_EQ(cfg.scanline_step_px, 16.0);
  rclcpp::shutdown();
}

}
}
