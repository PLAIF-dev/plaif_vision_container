#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "geometry.h"
#include "polishing-request.h"

namespace vision::polishing {

struct CameraModel final {
  std::uint32_t       width{0};
  std::uint32_t       height{0};
  Mat3d               intrinsics{};
  std::vector<double> dist_coeffs;
  Mat4d               t_cad2cam{};
};

struct UpperArmBound final {
  double joint1_deg{0.0};
  double min_joint2_deg{0.0};
  double max_joint2_deg{0.0};
};

struct WristRange final {
  double min_deg{0.0};
  double max_deg{0.0};
};

struct CellMotionConfig final {
  std::string                cell;
  Joints6d                   home_l{};
  Joints6d                   home_r{};
  Joints6d                   staging_l{};
  Joints6d                   staging_r{};
  std::vector<Joints6d>      seeds_l;
  std::vector<Joints6d>      seeds_r;
  std::vector<UpperArmBound> upper_arm_l;
  std::vector<UpperArmBound> upper_arm_r;
  std::vector<WristRange>    wrist_l;
  std::vector<WristRange>    wrist_r;
  std::array<double, 3>      flange_euler_xyz_rad{};
};

struct ArmRoleParts final {
  PartRole                 role{PartRole::kLines};
  std::vector<std::string> items;
};

struct CellAssignment final {
  std::string               cell;
  std::vector<ArmRoleParts> parts_l;
  std::vector<ArmRoleParts> parts_r;
};

struct ForceAxisConfig final {
  std::string           axis;
  std::string           mode;
  double                m{0.0};
  double                b{0.0};
  double                k{0.0};
  std::optional<double> ref_force;
  std::optional<double> kp;
  std::optional<double> ki;
  std::optional<double> imax;
};

struct ForceConfig final {
  std::array<double, 3>        af_offset_mm{};
  double                       max_dev_mm{100.0};
  double                       max_dev_deg{15.0};
  std::vector<ForceAxisConfig> compliance;
};

struct ShareRule final {
  std::string part;
  std::string cell;
  ArmSide     side{ArmSide::kLeft};
  double      beyond_m{0.02};
  double      gain_s{1.0};
};

struct LineAlongRule final {
  std::string part;
  double      tilt_deg{0.0};
};

struct PolicyConfig final {
  double                     ct_s{27.0};
  bool                       fit_to_ct{false};
  double                     ct_margin_s{0.20};
  int                        passes_default{4};
  int                        passes_min{2};
  int                        taught_passes{1};
  std::uint32_t              min_cells{2};
  double                     clearance_m{0.02};
  int                        steam_dio_idx{0};
  double                     movj_velocity_pct{70.0};
  double                     approach_velocity_mms{200.0};
  double                     approach_acceleration_pct{100.0};
  double                     press_velocity_mms{300.0};
  double                     press_acceleration_pct{100.0};
  double                     transit_velocity_pct{70.0};
  double                     transit_acceleration_pct{100.0};
  double                     sole_length_m{0.160};
  double                     sole_width_m{0.070};
  double                     sole_edge_m{0.010};
  double                     min_travel_m{0.06};
  double                     blend_cut_m{0.0005};
  double                     chord_tol_m{0.002};
  double                     sweep_step_m{0.005};
  double                     sweep_step_deg{1.0};
  std::uint32_t              max_points{64};
  std::vector<double>        hover_m;
  std::vector<double>        via_staging;
  double                     arm_gap_m{0.025};
  double                     arm_step_m{0.005};
  std::vector<double>        body_gap_m;
  std::vector<std::string>   body_gap_low_parts;
  std::vector<double>        body_gap_low_m;
  std::vector<double>        body_gap_hover_m;
  double                     body_gap_turn_deg{20.0};
  double                     turn_cost_s_per_deg{0.01};
  double                     nose_offset_m{0.040};
  double                     nose_heading_deg{65.0};
  double                     holds_turn_deg{90.0};
  double                     holds_shift_m{0.040};
  std::vector<std::string>   holds_front_parts;
  double                     holds_enough{0.97};
  double                     holds_min_gain{0.02};
  double                     holds_min_line_m{0.015};
  std::vector<double>        holds_lead_m;
  std::vector<LineAlongRule> holds_along;
  double                     wrist_gain{0.01};
  double                     group_stroke_s{2.0};
  double                     group_row_s{0.6};
  double                     group_apart_over{0.15};
  double                     group_near_m{0.14};
  double                     whole_crowded{0.70};
  double                     whole_seat_m{0.010};
  std::vector<ShareRule>     share_rules;
  double                     reorder_gain_s{1.0};
  double                     reorder_still_s{2.0};
  double                     reorder_same_s{0.2};
  double                     reorder_slack_s{0.3};
  double                     timing_drift_early{0.015};
  double                     timing_drift_late{0.025};
  double                     timing_drift_floor_s{0.05};
  std::vector<double>        tool_tweak_rot_z_deg;
  std::vector<double>        tool_tweak_tilt_y_deg;
  bool                       tool_tweak_half_turn{true};
  double                     overhead_start_s{0.01};
  double                     overhead_step_s{0.04};
  double                     overhead_dio_s{0.005};
  ForceConfig                force{};
  bool                       plate_contact{false};
};

struct SeatCodeEntry final {
  std::uint8_t model{0};
  std::uint8_t drive_type{0};
  std::uint8_t side{0};
  std::uint8_t material{0};
  std::string  seat_type;
  std::string  side_name;
};

struct PolishingConfigSnapshot final {
  CameraModel                   camera{};
  std::vector<CellMotionConfig> cells;
  std::vector<CellAssignment>   assignments;
  PolicyConfig                  policy{};
  std::vector<SeatCodeEntry>    seat_codes;
};

} // namespace vision::polishing
