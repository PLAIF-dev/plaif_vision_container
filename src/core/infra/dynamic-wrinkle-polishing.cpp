#include "infra/dynamic-wrinkle-polishing.h"

#include <plaif_logger/logger.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <utility>

namespace plaif_vision_container {

namespace {

struct WrinkleCluster final {
  double cx_px{0.0};
  double cy_px{0.0};
  int min_x{0};
  int max_x{0};
  int min_y{0};
  int max_y{0};
  int area_px{0};
};

inline constexpr double kWorkspaceSpanXMm = 600.0;
inline constexpr double kWorkspaceSpanYMm = 400.0;
inline constexpr double kApproachZMm = 280.0;
inline constexpr double kWorkZMm = 220.0;
inline constexpr double kApproachSpeedMmS = 180.0;
inline constexpr double kSteamSpeedMmS = 100.0;

auto MapPixelToWorkspaceX(double px_x,
                          int width) noexcept -> double {
  if (width <= 1) {
    return 0.0;
  }
  const double norm = px_x / static_cast<double>(width - 1);
  return (norm - 0.5) * kWorkspaceSpanXMm;
}

auto MapPixelToWorkspaceY(double px_y,
                          int height) noexcept -> double {
  if (height <= 1) {
    return 0.0;
  }
  const double norm = px_y / static_cast<double>(height - 1);
  return (norm - 0.5) * kWorkspaceSpanYMm;
}

auto FilterValidCells(const std::vector<std::string>& cell_names) -> std::vector<std::string> {
  std::vector<std::string> valid;
  valid.reserve(cell_names.size());
  for (const auto& cell : cell_names) {
    if (!cell.empty()) {
      valid.push_back(cell);
    }
  }
  return valid;
}

auto ExtractClusters(const WrinkleMaskView& mask) -> std::vector<WrinkleCluster> {
  cv::Mat binary(mask.height, mask.width, CV_8UC1, const_cast<std::uint8_t*>(mask.data), static_cast<std::size_t>(mask.stride_bytes));
  cv::Mat bin_norm;
  cv::threshold(binary, bin_norm, 0, 255, cv::THRESH_BINARY);

  cv::Mat labels;
  cv::Mat stats;
  cv::Mat centroids;
  const int comp_cnt = cv::connectedComponentsWithStats(bin_norm, labels, stats, centroids, 8, CV_32S);
  std::vector<WrinkleCluster> clusters;
  for (int i = 1; i < comp_cnt; ++i) {
    const int area = stats.at<int>(i, cv::CC_STAT_AREA);
    if (area <= 0) {
      continue;
    }
    const int left = stats.at<int>(i, cv::CC_STAT_LEFT);
    const int top = stats.at<int>(i, cv::CC_STAT_TOP);
    const int w = stats.at<int>(i, cv::CC_STAT_WIDTH);
    const int h = stats.at<int>(i, cv::CC_STAT_HEIGHT);
    clusters.push_back(WrinkleCluster{
        centroids.at<double>(i, 0),
        centroids.at<double>(i, 1),
        left,
        left + std::max(0, w - 1),
        top,
        top + std::max(0, h - 1),
        area,
    });
  }

  std::sort(clusters.begin(), clusters.end(), [](const WrinkleCluster& a, const WrinkleCluster& b) {
    if (a.cy_px != b.cy_px) {
      return a.cy_px < b.cy_px;
    }
    return a.cx_px < b.cx_px;
  });
  return clusters;
}

auto AppendClusterStroke(CellWaypointPlan& plan,
                         std::uint32_t& step_idx,
                         ArmId arm,
                         const WrinkleCluster& cluster,
                         int mask_w,
                         int mask_h) -> void {
  const double start_x = MapPixelToWorkspaceX(static_cast<double>(cluster.min_x), mask_w);
  const double end_x = MapPixelToWorkspaceX(static_cast<double>(cluster.max_x), mask_w);
  const double mid_y = MapPixelToWorkspaceY(cluster.cy_px, mask_h);

  plan.waypoints.push_back(PolishingWaypoint{step_idx++, arm, WaypointPose{start_x, mid_y, kApproachZMm, 180.0, 0.0, 0.0}, kApproachSpeedMmS, false});
  plan.waypoints.push_back(PolishingWaypoint{step_idx++, arm, WaypointPose{start_x, mid_y, kWorkZMm, 180.0, 0.0, 0.0}, kSteamSpeedMmS, true});
  plan.waypoints.push_back(PolishingWaypoint{step_idx++, arm, WaypointPose{end_x, mid_y, kWorkZMm, 180.0, 0.0, 0.0}, kSteamSpeedMmS, true});
  plan.waypoints.push_back(PolishingWaypoint{step_idx++, arm, WaypointPose{end_x, mid_y, kApproachZMm, 180.0, 0.0, 0.0}, kApproachSpeedMmS, false});
}

}

DynamicWrinklePolishing::DynamicWrinklePolishing(std::vector<std::string> cell_names)
    : cell_names_(std::move(cell_names)) {}

auto DynamicWrinklePolishing::ComputeWaypoints(const PolishingReq& req) -> PolishingRes {
  if (req.seat.seat_id.empty()) {
    return {PolishingErr::kSeatNotReady, {}, {}, "empty seat_id"};
  }
  if (req.wrinkle_mask.data == nullptr || req.wrinkle_mask.width <= 0 || req.wrinkle_mask.height <= 0 || req.wrinkle_mask.stride_bytes < req.wrinkle_mask.width) {
    return {PolishingErr::kInvalidMask, {}, {}, "invalid wrinkle mask"};
  }

  const auto valid_cells = FilterValidCells(cell_names_);
  if (valid_cells.empty()) {
    return {PolishingErr::kPlanningFailed, {}, {}, "no robot cells configured"};
  }

  const auto clusters = ExtractClusters(req.wrinkle_mask);
  if (clusters.empty()) {
    LogWarning("dynamic polishing empty mask seat_id={} -> blind-spot fallback", req.seat.seat_id);
    return ComputeBlindSpotWaypoints(req.seat);
  }

  PolishingRes res{};
  res.err = PolishingErr::kOk;
  res.cell_plans.resize(valid_cells.size());
  std::vector<std::uint32_t> step_counters(valid_cells.size(), 0U);
  for (std::size_t i = 0; i < valid_cells.size(); ++i) {
    res.cell_plans[i].cell = valid_cells[i];
  }

  res.overlay_marks.reserve(clusters.size());
  for (std::size_t i = 0; i < clusters.size(); ++i) {
    const auto& cluster = clusters[i];
    const double norm_x = req.wrinkle_mask.width > 1 ? (cluster.cx_px / static_cast<double>(req.wrinkle_mask.width)) : 0.0;
    const std::size_t raw_idx = static_cast<std::size_t>(norm_x * static_cast<double>(valid_cells.size()));
    const std::size_t cell_idx = std::min(raw_idx, valid_cells.size() - 1U);
    const double norm_y = req.wrinkle_mask.height > 1 ? (cluster.cy_px / static_cast<double>(req.wrinkle_mask.height)) : 0.0;
    const ArmId arm = norm_y < 0.5 ? ArmId::kArmL : ArmId::kArmR;

    AppendClusterStroke(res.cell_plans[cell_idx], step_counters[cell_idx], arm, cluster, req.wrinkle_mask.width, req.wrinkle_mask.height);
    res.overlay_marks.push_back(OverlayMark{static_cast<int>(cluster.cx_px), static_cast<int>(cluster.cy_px), true});
  }

  res.detail = "dynamic_wrinkle_clusters";
  LogInfo("dynamic polishing seat_id={} clusters={} cells={} marks={}", req.seat.seat_id, clusters.size(), res.cell_plans.size(), res.overlay_marks.size());
  return res;
}

auto DynamicWrinklePolishing::ComputeBlindSpotWaypoints(const SeatSpec& seat) -> PolishingRes {
  PolishingRes res{};
  if (seat.seat_id.empty()) {
    res.err = PolishingErr::kSeatNotReady;
    res.detail = "empty seat_id";
    return res;
  }
  const auto valid_cells = FilterValidCells(cell_names_);
  res.err = PolishingErr::kOk;
  res.detail = "blind_spot_fallback";
  res.cell_plans.reserve(valid_cells.size());
  for (std::size_t idx = 0; idx < valid_cells.size(); ++idx) {
    const double cell_offset_x = static_cast<double>(idx) * 150.0;
    CellWaypointPlan plan{};
    plan.cell = valid_cells[idx];
    plan.waypoints.push_back(PolishingWaypoint{0U, ArmId::kArmL, WaypointPose{50.0 + cell_offset_x, -120.0, kApproachZMm, 180.0, 0.0, 0.0}, kApproachSpeedMmS, false});
    plan.waypoints.push_back(PolishingWaypoint{1U, ArmId::kArmL, WaypointPose{50.0 + cell_offset_x, -120.0, 250.0, 180.0, 0.0, 0.0}, kSteamSpeedMmS, true});
    plan.waypoints.push_back(PolishingWaypoint{2U, ArmId::kArmL, WaypointPose{50.0 + cell_offset_x, -120.0, kApproachZMm, 180.0, 0.0, 0.0}, kApproachSpeedMmS, false});
    res.cell_plans.push_back(std::move(plan));
  }
  return res;
}

}
