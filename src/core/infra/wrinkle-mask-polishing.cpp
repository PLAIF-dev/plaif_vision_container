#include "infra/wrinkle-mask-polishing.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace plaif_vision_container {

namespace {

inline constexpr std::size_t kMaxOverlayMarks = 256U;

auto ActiveCells(const std::vector<std::string>& configured) -> std::vector<std::string> {
  std::vector<std::string> cells;
  cells.reserve(configured.size());
  for (const auto& cell : configured) {
    if (!cell.empty()) {
      cells.push_back(cell);
    }
  }
  return cells;
}

auto PixelToCellPose(int u_px,
                     int v_px,
                     int col_begin,
                     int col_end,
                     int height,
                     const WrinkleMaskPolishingCfg& cfg,
                     double cell_offset_x_mm) noexcept -> WaypointPose {
  const double span_x = static_cast<double>(std::max(1, col_end - col_begin));
  const double span_y = static_cast<double>(std::max(1, height));
  const double norm_x = (static_cast<double>(u_px - col_begin) + 0.5) / span_x;
  const double norm_y = (static_cast<double>(v_px) + 0.5) / span_y;
  const double x_mm = cell_offset_x_mm + (norm_x - 0.5) * cfg.work_width_mm;
  const double y_mm = (norm_y - 0.5) * cfg.work_height_mm;
  return WaypointPose{x_mm, y_mm, cfg.work_z_mm, 180.0, 0.0, 0.0};
}

auto AppendPreliminarySweep(CellWaypointPlan& plan,
                            const WrinkleMaskPolishingCfg& cfg,
                            double cell_offset_x_mm) -> void {
  const double half_w = cfg.work_width_mm * 0.4;
  const double y_l = -cfg.work_height_mm * 0.25;
  const double y_r = cfg.work_height_mm * 0.25;
  std::uint32_t step = 0U;

  plan.waypoints.push_back(PolishingWaypoint{step++, ArmId::kArmL, WaypointPose{cell_offset_x_mm - half_w, y_l, cfg.work_z_mm, 180.0, 0.0, 0.0}, cfg.preliminary_speed_mm_s, false});
  plan.waypoints.push_back(PolishingWaypoint{step++, ArmId::kArmL, WaypointPose{cell_offset_x_mm + half_w, y_l, cfg.work_z_mm, 180.0, 0.0, 0.0}, cfg.preliminary_speed_mm_s, true});
  plan.waypoints.push_back(PolishingWaypoint{step++, ArmId::kArmL, WaypointPose{cell_offset_x_mm + half_w, y_l, cfg.work_z_mm, 180.0, 0.0, 0.0}, cfg.preliminary_speed_mm_s, false});

  plan.waypoints.push_back(PolishingWaypoint{step++, ArmId::kArmR, WaypointPose{cell_offset_x_mm - half_w, y_r, cfg.work_z_mm, 180.0, 0.0, 0.0}, cfg.preliminary_speed_mm_s, false});
  plan.waypoints.push_back(PolishingWaypoint{step++, ArmId::kArmR, WaypointPose{cell_offset_x_mm + half_w, y_r, cfg.work_z_mm, 180.0, 0.0, 0.0}, cfg.preliminary_speed_mm_s, true});
  plan.waypoints.push_back(PolishingWaypoint{step++, ArmId::kArmR, WaypointPose{cell_offset_x_mm + half_w, y_r, cfg.work_z_mm, 180.0, 0.0, 0.0}, cfg.preliminary_speed_mm_s, false});
}

auto CountWrinklePixels(const WrinkleMaskView& mask) noexcept -> std::size_t {
  std::size_t count = 0U;
  for (int v = 0; v < mask.height; ++v) {
    const std::uint8_t* row = mask.data + static_cast<std::size_t>(v) * static_cast<std::size_t>(mask.stride_bytes);
    for (int u = 0; u < mask.width; ++u) {
      if (row[u] != 0U) {
        ++count;
      }
    }
  }
  return count;
}

}

WrinkleMaskPolishing::WrinkleMaskPolishing(WrinkleMaskPolishingCfg cfg)
    : cfg_(std::move(cfg)) {}

auto WrinkleMaskPolishing::ComputeWaypoints(const PolishingReq& req) -> PolishingRes {
  if (req.seat.seat_id.empty()) {
    return {PolishingErr::kSeatNotReady, {}, {}, "empty seat_id"};
  }
  if (req.wrinkle_mask.data == nullptr || req.wrinkle_mask.width <= 0 || req.wrinkle_mask.height <= 0 || req.wrinkle_mask.stride_bytes < req.wrinkle_mask.width) {
    return {PolishingErr::kInvalidMask, {}, {}, "invalid wrinkle mask"};
  }

  const auto cells = ActiveCells(cfg_.cell_names);
  if (cells.empty()) {
    return {PolishingErr::kPlanningFailed, {}, {}, "no configured robot cells"};
  }

  const std::size_t total_px = static_cast<std::size_t>(req.wrinkle_mask.width) * static_cast<std::size_t>(req.wrinkle_mask.height);
  const std::size_t wrinkled_px = CountWrinklePixels(req.wrinkle_mask);
  const double coverage = static_cast<double>(wrinkled_px) / static_cast<double>(std::max<std::size_t>(1U, total_px));

  PolishingRes res{};
  res.err = PolishingErr::kOk;
  res.cell_plans.reserve(cells.size());

  const int num_cells = static_cast<int>(cells.size());
  const int step_px = std::max(1, static_cast<int>(std::lround(cfg_.scanline_step_px)));

  if (coverage < cfg_.preliminary_coverage_threshold) {
    res.detail = "preliminary_sweep_fallback";
    for (int idx = 0; idx < num_cells; ++idx) {
      CellWaypointPlan plan{};
      plan.cell = cells[static_cast<std::size_t>(idx)];
      AppendPreliminarySweep(plan, cfg_, static_cast<double>(idx) * 150.0);
      res.cell_plans.push_back(std::move(plan));
    }
    return res;
  }

  res.detail = "dynamic_wrinkle_mask";
  const int mid_y = req.wrinkle_mask.height / 2;
  for (int idx = 0; idx < num_cells; ++idx) {
    const int col_begin = (req.wrinkle_mask.width * idx) / num_cells;
    const int col_end = (req.wrinkle_mask.width * (idx + 1)) / num_cells;
    const double cell_offset_x = static_cast<double>(idx) * 150.0;

    CellWaypointPlan plan{};
    plan.cell = cells[static_cast<std::size_t>(idx)];
    std::uint32_t step_idx = 0U;

    for (int v = 0; v < req.wrinkle_mask.height; v += step_px) {
      const std::uint8_t* row = req.wrinkle_mask.data + static_cast<std::size_t>(v) * static_cast<std::size_t>(req.wrinkle_mask.stride_bytes);
      const ArmId arm = (v < mid_y) ? ArmId::kArmL : ArmId::kArmR;
      const bool reverse = ((v / step_px) % 2) != 0;

      int u = col_begin;
      while (u < col_end) {
        while (u < col_end && row[u] == 0U) {
          ++u;
        }
        if (u >= col_end) {
          break;
        }
        const int run_start = u;
        while (u < col_end && row[u] != 0U) {
          ++u;
        }
        const int run_end = u - 1;
        const int u_first = reverse ? run_end : run_start;
        const int u_last = reverse ? run_start : run_end;

        const auto p_start = PixelToCellPose(u_first, v, col_begin, col_end, req.wrinkle_mask.height, cfg_, cell_offset_x);
        const auto p_end = PixelToCellPose(u_last, v, col_begin, col_end, req.wrinkle_mask.height, cfg_, cell_offset_x);
        plan.waypoints.push_back(PolishingWaypoint{step_idx++, arm, p_start, cfg_.speed_mm_s, false});
        plan.waypoints.push_back(PolishingWaypoint{step_idx++, arm, p_end, cfg_.speed_mm_s, true});
        plan.waypoints.push_back(PolishingWaypoint{step_idx++, arm, p_end, cfg_.speed_mm_s, false});

        if (res.overlay_marks.size() < kMaxOverlayMarks) {
          res.overlay_marks.push_back(OverlayMark{(run_start + run_end) / 2, v, true});
        }
      }
    }

    res.cell_plans.push_back(std::move(plan));
  }

  return res;
}

auto WrinkleMaskPolishing::ComputeBlindSpotWaypoints(const SeatSpec& seat) -> PolishingRes {
  PolishingRes res{};
  if (seat.seat_id.empty()) {
    res.err = PolishingErr::kSeatNotReady;
    res.detail = "empty seat_id";
    return res;
  }
  const auto cells = ActiveCells(cfg_.cell_names);
  res.err = PolishingErr::kOk;
  res.detail = "blind_spot_fallback";
  res.cell_plans.reserve(cells.size());
  for (const auto& cell : cells) {
    CellWaypointPlan plan{};
    plan.cell = cell;
    plan.waypoints.push_back(PolishingWaypoint{0U, ArmId::kArmL, WaypointPose{50.0, -120.0, 250.0, 180.0, 0.0, 0.0}, 100.0, true});
    res.cell_plans.push_back(std::move(plan));
  }
  return res;
}

}
