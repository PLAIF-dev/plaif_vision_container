#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "geometry.h"
#include "polishing-config.h"

namespace vision::polishing {

struct SegmentId final {
  std::string   part;
  std::uint32_t index{0};
};

struct MoveJPoint final {
  Joints6d joints_deg{};
  double   blend_m{0.0};
};

struct MoveJOp final {
  std::vector<MoveJPoint> points;
  double                  velocity_pct{70.0};
  double                  acceleration_pct{100.0};
};

struct MoveLPoint final {
  Pose6d                  tcp_pose{};
  std::optional<Joints6d> joints_deg;
  double                  blend_m{0.0};
};

struct MoveLOp final {
  std::vector<MoveLPoint>    points;
  double                     velocity_mms{200.0};
  double                     acceleration_pct{100.0};
  bool                       force_enabled{false};
  std::optional<ForceConfig> force;
};

struct DioOp final {
  int  channel{0};
  bool high{false};
};

using MotionOpPayload = std::variant<MoveJOp, MoveLOp, DioOp>;

struct MotionOp final {
  std::string              tag;
  std::optional<SegmentId> segment;
  MotionOpPayload          payload;
  double                   duration_s{0.0};
};

enum class CutKind : std::uint8_t {
  kClearance = 0,
  kWait      = 1,
  kOrder     = 2,
};

struct SyncCut final {
  std::size_t op_idx_l{0};
  std::size_t op_idx_r{0};
  CutKind     kind{CutKind::kClearance};
};

struct DroppedSegmentReport final {
  SegmentId   segment{};
  std::string reason;
};

struct CellPlanReport final {
  double                            est_cycle_s{0.0};
  double                            est_cycle_l_s{0.0};
  double                            est_cycle_r_s{0.0};
  double                            covered_ratio{0.0};
  std::vector<DroppedSegmentReport> dropped;
};

struct CellPlan final {
  std::string           cell;
  std::vector<MotionOp> ops_l;
  std::vector<MotionOp> ops_r;
  std::vector<SyncCut>  sync_cuts;
  CellPlanReport        report{};
};

} // namespace vision::polishing
