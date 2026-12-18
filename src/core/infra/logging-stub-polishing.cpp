#include "infra/logging-stub-polishing.h"

#include <plaif_logger/logger.h>

#include <utility>

namespace plaif_vision_container {

LoggingStubPolishing::LoggingStubPolishing(std::vector<std::string> cell_names)
    : cell_names_(std::move(cell_names)) {}

auto LoggingStubPolishing::ComputeWaypoints(const PolishingReq& req) -> PolishingRes {
  if (req.seat.seat_id.empty()) {
    LogError("polishing stub invalid empty seat_id");
    return {PolishingErr::kSeatNotReady, {}, {}, "empty seat_id"};
  }
  if (req.wrinkle_mask.data == nullptr || req.wrinkle_mask.width <= 0 || req.wrinkle_mask.height <= 0 || req.wrinkle_mask.stride_bytes < req.wrinkle_mask.width) {
    LogError("polishing stub invalid mask dims={}x{} stride={}", req.wrinkle_mask.width, req.wrinkle_mask.height, req.wrinkle_mask.stride_bytes);
    return {PolishingErr::kInvalidMask, {}, {}, "invalid wrinkle mask"};
  }

  PolishingRes res{};
  res.err = PolishingErr::kOk;
  res.cell_plans.reserve(cell_names_.size());
  std::size_t total_waypoints = 0U;
  for (std::size_t idx = 0; idx < cell_names_.size(); ++idx) {
    const auto& cell = cell_names_[idx];
    if (cell.empty()) {
      continue;
    }
    const double cell_offset_x = static_cast<double>(idx) * 150.0;
    CellWaypointPlan plan{};
    plan.cell = cell;
    plan.waypoints.push_back(PolishingWaypoint{0U, ArmId::kArmL, WaypointPose{100.0 + cell_offset_x, -40.0, 220.0, 180.0, 0.0, 0.0}, 120.0, true});
    plan.waypoints.push_back(PolishingWaypoint{1U, ArmId::kArmR, WaypointPose{100.0 + cell_offset_x, 40.0, 220.0, 180.0, 0.0, 0.0}, 120.0, true});
    total_waypoints += plan.waypoints.size();
    res.cell_plans.push_back(std::move(plan));
  }
  res.overlay_marks.push_back(OverlayMark{req.wrinkle_mask.width / 2, req.wrinkle_mask.height / 2, req.wrinkle_mask.data[0] != 0U});
  LogInfo("polishing stub input(seat_id={}, mask={}x{}, stride={}) -> output(err=kOk, cells={}, total_waypoints={}, overlay_marks={})", req.seat.seat_id, req.wrinkle_mask.width,
          req.wrinkle_mask.height, req.wrinkle_mask.stride_bytes, res.cell_plans.size(), total_waypoints, res.overlay_marks.size());
  return res;
}

auto LoggingStubPolishing::ComputeBlindSpotWaypoints(const SeatSpec& seat) -> PolishingRes {
  PolishingRes res{};
  res.err = PolishingErr::kOk;
  res.cell_plans.reserve(cell_names_.size());
  std::size_t total_waypoints = 0U;
  for (const auto& cell : cell_names_) {
    if (cell.empty()) {
      continue;
    }
    CellWaypointPlan plan{};
    plan.cell = cell;
    plan.waypoints.push_back(PolishingWaypoint{0U, ArmId::kArmL, WaypointPose{50.0, -120.0, 250.0, 180.0, 0.0, 0.0}, 100.0, true});
    total_waypoints += plan.waypoints.size();
    res.cell_plans.push_back(std::move(plan));
  }
  LogWarning("polishing stub blind-spot fallback input(seat_id={}) -> output(err=kOk, cells={}, total_waypoints={})", seat.seat_id, res.cell_plans.size(), total_waypoints);
  return res;
}

}
