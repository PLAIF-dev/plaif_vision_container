#include "infra/blind-spot-polishing.h"

#include <utility>

namespace plaif_vision_container {

BlindSpotPolishing::BlindSpotPolishing(std::vector<std::string> cell_names)
    : cell_names_(std::move(cell_names)) {}

auto BlindSpotPolishing::ComputeWaypoints(const PolishingReq& req) -> PolishingRes {
  if (req.wrinkle_mask.data == nullptr || req.wrinkle_mask.width <= 0 || req.wrinkle_mask.height <= 0) {
    return {PolishingErr::kInvalidMask, {}, {}, "invalid wrinkle mask"};
  }
  return ComputeBlindSpotWaypoints(req.seat);
}

auto BlindSpotPolishing::ComputeBlindSpotWaypoints(const SeatSpec& seat) -> PolishingRes {
  PolishingRes res{};
  if (seat.seat_id.empty()) {
    res.err = PolishingErr::kSeatNotReady;
    res.detail = "empty seat_id";
    return res;
  }
  res.err = PolishingErr::kOk;
  res.cell_plans.reserve(cell_names_.size());
  for (const auto& cell : cell_names_) {
    if (cell.empty()) {
      continue;
    }
    CellWaypointPlan plan{};
    plan.cell = cell;
    plan.waypoints.push_back(PolishingWaypoint{0U, ArmId::kArmL, WaypointPose{50.0, -120.0, 250.0, 180.0, 0.0, 0.0}, 100.0, true});
    res.cell_plans.push_back(std::move(plan));
  }
  return res;
}

}
