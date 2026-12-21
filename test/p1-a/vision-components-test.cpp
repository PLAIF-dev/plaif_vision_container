#include <gtest/gtest.h>
#include <plaif_logger/logger.h>
#include <plaif_vision_container/alarm-code-map.h>
#include <plaif_vision_container/artifact-policy.h>
#include <plaif_vision_container/route-schema.h>
#include <plaif_vision_container/steam-vision-composition.h>

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace plaif_vision_container {
namespace {

class StaticCamera final : public sw_zivid_camera::IZividCamera {
 public:
  auto Connect() -> sw_zivid_camera::ZividCamErr override { return sw_zivid_camera::ZividCamErr::kOk; }
  auto Disconnect() noexcept -> void override {}
  auto State() const noexcept -> sw_zivid_camera::ZividCamState override { return sw_zivid_camera::ZividCamState::kReady; }

  auto Capture(const sw_zivid_camera::ZividCaptureReq&,
               sw_zivid_camera::ZividFrameBuf&) -> sw_zivid_camera::ZividCaptureRes override {
    return {sw_zivid_camera::ZividCamErr::kOk, 4, 4, "ZVD-P1A", ""};
  }
};

class StaticSegmenter final : public sw_segmentation::IWrinkleSegmenter {
 public:
  auto Initialize() -> sw_segmentation::SegStatus override { return {}; }
  auto State() const noexcept -> sw_segmentation::SegState override { return sw_segmentation::SegState::kReady; }

  auto Segment(const sw_segmentation::NormalSnrView&,
               const sw_segmentation::SegParams&,
               sw_segmentation::MaskBuf&) -> sw_segmentation::SegStatus override {
    return {};
  }

  auto Shutdown() noexcept -> void override {}
};

class PresetPolisher final : public IPolishing {
 public:
  explicit PresetPolisher(PolishingRes res)
      : res_(std::move(res)) {}

  auto ComputeWaypoints(const PolishingReq&) -> PolishingRes override { return res_; }
  auto ComputeBlindSpotWaypoints(const SeatSpec&) -> PolishingRes override { return res_; }

 private:
  PolishingRes res_;
};

class NoopStageReporter final : public IStageReporter {
 public:
  auto OnStageStarted(const std::string&,
                      const VisionStageProgress&) -> void override {}
};

auto ReadBinaryPrefix(const std::filesystem::path& path,
                      std::size_t count) -> std::vector<std::uint8_t> {
  std::ifstream ifs(path, std::ios::binary);
  std::vector<std::uint8_t> out(count, 0U);
  ifs.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(count));
  out.resize(static_cast<std::size_t>(ifs.gcount()));
  return out;
}

auto FormatDayDir(std::time_t ts) -> std::pair<std::string,
                                               std::string> {
  std::tm local{};
  localtime_r(&ts, &local);
  char month[16]{};
  char day[16]{};
  std::snprintf(month, sizeof(month), "%02d.%02d", (local.tm_year + 1900) % 100, local.tm_mon + 1);
  std::snprintf(day, sizeof(day), "%02d%02d%02d", (local.tm_year + 1900) % 100, local.tm_mon + 1, local.tm_mday);
  return {month, day};
}

// test/p1-a/plan.md P1-A B1
TEST(VisionComponentsTest,
     MapsAllVisionAlarmCodesToControlAndDetailKeys) {
  EXPECT_EQ(MapVisionAlarmCode(VisionAlarmCode::kOk).control_alarm_code, 0U);
  EXPECT_EQ(MapVisionAlarmCode(VisionAlarmCode::kBusyRejected).control_alarm_code, 2602U);
  EXPECT_STREQ(MapVisionAlarmCode(VisionAlarmCode::kBusyRejected).control_alarm_key, "vision_rejected");
  EXPECT_EQ(MapVisionAlarmCode(VisionAlarmCode::kCaptureFailed).detail_alarm_code, 2611U);
  EXPECT_EQ(MapVisionAlarmCode(VisionAlarmCode::kSegmentationFailed).detail_alarm_code, 2612U);
  EXPECT_EQ(MapVisionAlarmCode(VisionAlarmCode::kGpuFaultFallback).detail_alarm_code, 2613U);
  EXPECT_EQ(MapVisionAlarmCode(VisionAlarmCode::kPolishingFailed).detail_alarm_code, 2614U);
  EXPECT_EQ(MapVisionAlarmCode(VisionAlarmCode::kArtifactWriteFailed).detail_alarm_code, 2615U);
  EXPECT_EQ(MapVisionAlarmCode(VisionAlarmCode::kCanceled).control_alarm_code, 2603U);
  EXPECT_STREQ(MapVisionAlarmCode(VisionAlarmCode::kCanceled).control_alarm_key, "vision_timeout");
  EXPECT_EQ(MapVisionWireErrorCode(255U).control_alarm_code, 2604U);
  EXPECT_STREQ(MapVisionWireErrorCode(255U).control_alarm_key, "vision_error");
}

// test/p1-a/plan.md P1-A B2
TEST(VisionComponentsTest,
     SerializesWrinkleRouterV1UnitsSyncAndEscapesJson) {
  PolishingRes preset{PolishingErr::kOk,
                      {CellWaypointPlan{"robot_1",
                                        {PolishingWaypoint{0U, ArmId::kArmL, WaypointPose{1000.0, -500.0, 250.0, 180.0, 0.0, 90.0}, 150.0, true},
                                         PolishingWaypoint{1U, ArmId::kArmR, WaypointPose{500.0, 0.0, 200.0, 0.0, 90.0, 0.0}, 100.0, false}}}},
                      {},
                      ""};
  VisionSessionCfg cfg{4, 4, "/etc/plaif/lr110.yml", {}};
  cfg.cell_names = {"robot_1"};
  auto session = BuildVisionSessionWithDeps(cfg, std::make_shared<StaticCamera>(), std::make_shared<StaticSegmenter>(), std::make_shared<PresetPolisher>(preset), nullptr);
  NoopStageReporter reporter{};

  const std::string special_seat_id = "SEAT\"QUOTE\\SLASH";
  const auto outcome = session->ExecuteGoal(SeatSpec{special_seat_id, 1U, 1U, 1U, 1U}, reporter);
  EXPECT_EQ(outcome.error_code, 0U);
  ASSERT_EQ(outcome.routes.size(), 1U);
  const auto validation = ValidateWrinkleRouteJson(outcome.routes[0].route_json);
  ASSERT_TRUE(validation.valid) << validation.err_detail;

  const auto doc = nlohmann::json::parse(outcome.routes[0].route_json);
  std::string parsed_seat;
  doc["seat_id"].get_to(parsed_seat);
  EXPECT_EQ(parsed_seat, special_seat_id);
  EXPECT_EQ(doc["schema_version"], kWrinkleRouterSchemaVersion);
  EXPECT_EQ(doc["units"]["linear"], "m");
  EXPECT_EQ(doc["units"]["angular"], "rad");
  ASSERT_EQ(doc["leftMove"].size(), 1U);
  double x_m = 0.0;
  double rx_rad = 0.0;
  double speed_m_s = 0.0;
  doc["leftMove"][0]["pose"][0].get_to(x_m);
  doc["leftMove"][0]["pose"][3].get_to(rx_rad);
  doc["leftMove"][0]["speed_m_s"].get_to(speed_m_s);
  EXPECT_NEAR(x_m, 1.0, 1e-6);
  EXPECT_NEAR(rx_rad, 3.14159265358979323846, 1e-6);
  EXPECT_NEAR(speed_m_s, 0.15, 1e-6);
  ASSERT_EQ(doc["leftSteam"].size(), 2U);
  EXPECT_EQ(doc["leftSteam"][0]["steam"], true);
  EXPECT_EQ(doc["leftSteam"][0]["syncWait"], doc["leftMove"][0]["sync"]);
  EXPECT_EQ(doc["leftSteam"][1]["steam"], false);
}

// test/p1-a/plan.md P1-A B3
TEST(VisionComponentsTest,
     RejectsInvalidAndOversizedRouteJsonOver4MiB) {
  EXPECT_FALSE(ValidateWrinkleRouteJson("").valid);
  EXPECT_FALSE(ValidateWrinkleRouteJson("{bad json").valid);
  EXPECT_FALSE(
      ValidateWrinkleRouteJson(
          R"({"schema_version":"wrinkle_router.v1","seat_id":"S","cell":"robot_1","mode":"m","units":{"linear":"mm","angular":"rad"},"leftMove":[],"rightMove":[],"leftSteam":[],"rightSteam":[]})")
          .valid);
  EXPECT_FALSE(
      ValidateWrinkleRouteJson(R"({"schema_version":"wrinkle_router.v1","seat_id":"S","cell":"robot_1","mode":"m","units":{"linear":"m","angular":"rad"},"leftMove":[],"rightMove":[],"leftSteam":[]})")
          .valid);
  EXPECT_FALSE(
      ValidateWrinkleRouteJson(
          R"({"schema_version":"wrinkle_router.v1","seat_id":"S","cell":"robot_1","mode":"m","units":{"linear":"m","angular":"rad"},"leftMove":[],"rightMove":[],"leftSteam":[{"syncWait":99,"steam":true},{"syncWait":99,"steam":false}],"rightSteam":[]})")
          .valid);
  EXPECT_FALSE(
      ValidateWrinkleRouteJson(
          R"({"schema_version":"wrinkle_router.v1","seat_id":"S","cell":"robot_1","mode":"m","units":{"linear":"m","angular":"rad"},"leftMove":[{"step":0,"pose":[0,0,0,0,0,0],"speed_m_s":0.1,"sync":1}],"rightMove":[],"leftSteam":[{"syncWait":1,"steam":true}],"rightSteam":[]})")
          .valid);

  const std::string oversized(kMaxRouteJsonBytes + 1U, 'a');
  const auto res = ValidateWrinkleRouteJson(oversized);
  EXPECT_FALSE(res.valid);
  EXPECT_NE(res.err_detail.find("4 MiB"), std::string::npos);
}

// test/p1-a/plan.md P1-A B4
TEST(VisionComponentsTest,
     WritesAtomicOverlayJpegAndRawPngUnderLoggerPictures) {
  const auto log_root = std::filesystem::temp_directory_path() / "plaif_vision_p1a_artifacts";
  std::filesystem::remove_all(log_root);
  setenv("PLAIF_LOG_DIR", log_root.c_str(), 1);
  auto logger = plaif::logger::Configure("vision_components_test");
  (void)logger;

  auto writer = BuildDiskArtifactWriter("", 180);
  const int w = 16;
  const int h = 12;
  std::vector<std::uint8_t> rgb(static_cast<std::size_t>(w * h * 3), 120U);
  std::vector<std::uint8_t> mask(static_cast<std::size_t>(w * h), 0U);
  mask[static_cast<std::size_t>(3 * w + 4)] = 255U;
  std::vector<OverlayMark> marks{OverlayMark{4, 3, true}};

  ArtifactBundleView bundle{"SEAT_ART_001", rgb.data(), rgb.size(), mask.data(), mask.size(), w, h, &marks};
  ASSERT_TRUE(writer->WriteSeatArtifacts(bundle));

  const auto pic_dir = plaif::logger::CurrentLogDirectory() / "pictures";
  const auto overlay_path = pic_dir / "SEAT_ART_001_overlay.jpeg";
  const auto raw_path = pic_dir / "SEAT_ART_001_raw.png";
  ASSERT_TRUE(std::filesystem::exists(overlay_path));
  ASSERT_TRUE(std::filesystem::exists(raw_path));

  const auto jpg_hdr = ReadBinaryPrefix(overlay_path, 3U);
  ASSERT_EQ(jpg_hdr.size(), 3U);
  EXPECT_EQ(jpg_hdr[0], 0xFFU);
  EXPECT_EQ(jpg_hdr[1], 0xD8U);
  EXPECT_EQ(jpg_hdr[2], 0xFFU);

  const auto png_hdr = ReadBinaryPrefix(raw_path, 4U);
  ASSERT_EQ(png_hdr.size(), 4U);
  EXPECT_EQ(png_hdr[0], 0x89U);
  EXPECT_EQ(png_hdr[1], 0x50U);
  EXPECT_EQ(png_hdr[2], 0x4EU);
  EXPECT_EQ(png_hdr[3], 0x47U);

  for (const auto& entry : std::filesystem::directory_iterator(pic_dir)) {
    EXPECT_EQ(entry.path().string().find(".tmp."), std::string::npos);
  }
}

// test/p1-a/plan.md P1-A B5
TEST(VisionComponentsTest,
     RejectsUnsafeSeatIdPathTraversalAndPrunesOnlyExpiredOverlays) {
  EXPECT_FALSE(IsSafeSeatId(""));
  EXPECT_FALSE(IsSafeSeatId("."));
  EXPECT_FALSE(IsSafeSeatId(".."));
  EXPECT_FALSE(IsSafeSeatId("../escape"));
  EXPECT_FALSE(IsSafeSeatId("a/b"));
  EXPECT_FALSE(IsSafeSeatId("a\\b"));
  EXPECT_TRUE(IsSafeSeatId("SEAT_2026-12.01"));

  const auto root = std::filesystem::temp_directory_path() / "plaif_vision_p1a_retention";
  std::filesystem::remove_all(root);
  const std::time_t now_sec = std::time(nullptr);
  const auto [old_m, old_d] = FormatDayDir(now_sec - static_cast<std::time_t>(200) * 24 * 60 * 60);
  const auto [new_m, new_d] = FormatDayDir(now_sec - static_cast<std::time_t>(10) * 24 * 60 * 60);

  const auto old_pic = root / old_m / old_d / "pictures";
  const auto new_pic = root / new_m / new_d / "pictures";
  std::filesystem::create_directories(old_pic);
  std::filesystem::create_directories(new_pic);
  {
    std::ofstream(old_pic / "OLD_overlay.jpeg") << "old";
    std::ofstream(old_pic / "OLD_raw.png") << "keep_old_raw";
    std::ofstream(new_pic / "NEW_overlay.jpeg") << "new";
    std::ofstream(new_pic / "NEW_raw.png") << "keep_new_raw";
  }

  const std::size_t pruned = PruneExpiredOverlayJpegs(root, now_sec, 180);
  EXPECT_EQ(pruned, 1U);
  EXPECT_FALSE(std::filesystem::exists(old_pic / "OLD_overlay.jpeg"));
  EXPECT_TRUE(std::filesystem::exists(old_pic / "OLD_raw.png"));
  EXPECT_TRUE(std::filesystem::exists(new_pic / "NEW_overlay.jpeg"));
  EXPECT_TRUE(std::filesystem::exists(new_pic / "NEW_raw.png"));
}

// test/p1-a/plan.md P1-A B6
TEST(VisionComponentsTest,
     PlansDynamicWrinkleClustersAcrossCellsAndArms) {
  auto polisher = BuildDynamicPolishing({"robot_1", "robot_2"});
  const int w = 40;
  const int h = 20;
  std::vector<std::uint8_t> mask(static_cast<std::size_t>(w * h), 0U);
  for (int y = 2; y <= 5; ++y) {
    for (int x = 3; x <= 8; ++x) {
      mask[static_cast<std::size_t>(y * w + x)] = 255U;
    }
  }
  for (int y = 13; y <= 17; ++y) {
    for (int x = 28; x <= 35; ++x) {
      mask[static_cast<std::size_t>(y * w + x)] = 255U;
    }
  }

  const PolishingReq req{SeatSpec{"SEAT_DYN_01", 1U, 1U, 1U, 1U}, WrinkleMaskView{mask.data(), w, h, w}};
  const auto res = polisher->ComputeWaypoints(req);
  EXPECT_EQ(res.err, PolishingErr::kOk);
  ASSERT_EQ(res.cell_plans.size(), 2U);
  EXPECT_EQ(res.cell_plans[0].cell, "robot_1");
  EXPECT_EQ(res.cell_plans[1].cell, "robot_2");
  ASSERT_EQ(res.cell_plans[0].waypoints.size(), 4U);
  ASSERT_EQ(res.cell_plans[1].waypoints.size(), 4U);
  EXPECT_EQ(res.cell_plans[0].waypoints[0].arm, ArmId::kArmL);
  EXPECT_EQ(res.cell_plans[1].waypoints[0].arm, ArmId::kArmR);
  EXPECT_FALSE(res.cell_plans[0].waypoints[0].steam_on);
  EXPECT_TRUE(res.cell_plans[0].waypoints[1].steam_on);
  EXPECT_FALSE(res.cell_plans[0].waypoints[3].steam_on);
  EXPECT_EQ(res.overlay_marks.size(), 2U);
}

// test/p1-a/plan.md P1-A B7
TEST(VisionComponentsTest,
     FallsBackToBlindSpotWaypointsWhenMaskIsEmpty) {
  auto polisher = BuildDynamicPolishing({"robot_1", "robot_2"});
  const int w = 16;
  const int h = 16;
  std::vector<std::uint8_t> empty_mask(static_cast<std::size_t>(w * h), 0U);
  const PolishingReq req{SeatSpec{"SEAT_EMPTY_MASK", 1U, 1U, 1U, 1U}, WrinkleMaskView{empty_mask.data(), w, h, w}};
  const auto res = polisher->ComputeWaypoints(req);
  EXPECT_EQ(res.err, PolishingErr::kOk);
  EXPECT_EQ(res.detail, "blind_spot_fallback");
  ASSERT_EQ(res.cell_plans.size(), 2U);
  EXPECT_FALSE(res.cell_plans[0].waypoints.empty());
  EXPECT_FALSE(res.cell_plans[1].waypoints.empty());
}

}
}
