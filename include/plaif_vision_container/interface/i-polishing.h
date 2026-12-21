#pragma once

#include <plaif_vision_container/vision-container-export.h>

#include <cstdint>
#include <string>
#include <vector>

namespace plaif_vision_container {

struct SeatSpec final {
  std::string seat_id;
  std::uint8_t model{0};
  std::uint8_t drive_type{0};
  std::uint8_t side{0};
  std::uint8_t material{0};
};

struct WrinkleMaskView final {
  const std::uint8_t* data{nullptr};
  int width{0};
  int height{0};
  int stride_bytes{0};
};

enum class ArmId : std::uint8_t {
  kArmL = 0,
  kArmR = 1,
};

struct WaypointPose final {
  double x_mm{0.0};
  double y_mm{0.0};
  double z_mm{0.0};
  double rx_deg{0.0};
  double ry_deg{0.0};
  double rz_deg{0.0};
};

struct StudioPose final {
  double x_m{0.0};
  double y_m{0.0};
  double z_m{0.0};
  double rx_rad{0.0};
  double ry_rad{0.0};
  double rz_rad{0.0};
};

VISION_CONTAINER_EXPORT auto ToStudioPose(const WaypointPose& pose_mm_deg) noexcept -> StudioPose;

struct PolishingWaypoint final {
  std::uint32_t step_idx{0};
  ArmId arm{ArmId::kArmL};
  WaypointPose tcp_pose{};
  double speed_mm_s{0.0};
  bool steam_on{false};
};

struct CellWaypointPlan final {
  std::string cell;
  std::vector<PolishingWaypoint> waypoints;
};

struct OverlayMark final {
  int u_px{0};
  int v_px{0};
  bool wrinkled{false};
};

enum class PolishingErr : std::uint8_t {
  kOk = 0,
  kInvalidMask = 1,
  kSeatNotReady = 2,
  kCalibrationMissing = 3,
  kPlanningFailed = 4,
  kNotInitialized = 5,
};

struct PolishingReq final {
  SeatSpec seat{};
  WrinkleMaskView wrinkle_mask{};
};

struct PolishingRes final {
  PolishingErr err{PolishingErr::kOk};
  std::vector<CellWaypointPlan> cell_plans;
  std::vector<OverlayMark> overlay_marks;
  std::string detail;
};

struct CellRoutePlan final {
  std::string cell;
  std::string route_json;
};

class VISION_CONTAINER_EXPORT IPolishing {
 public:
  virtual ~IPolishing();

  virtual auto ComputeWaypoints(const PolishingReq& req) -> PolishingRes = 0;
  virtual auto ComputeBlindSpotWaypoints(const SeatSpec& seat) -> PolishingRes = 0;
};

}
