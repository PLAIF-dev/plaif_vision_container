#pragma once

#include <plaif_vision_container/interface/i-polishing.h>

#include <string>
#include <vector>

namespace plaif_vision_container {

struct WrinkleMaskPolishingCfg final {
  std::vector<std::string> cell_names{"robot_1", "robot_2"};
  double preliminary_coverage_threshold{0.005};
  double scanline_step_px{16.0};
  double work_width_mm{600.0};
  double work_height_mm{400.0};
  double work_z_mm{220.0};
  double speed_mm_s{120.0};
  double preliminary_speed_mm_s{100.0};
};

class WrinkleMaskPolishing final : public IPolishing {
 public:
  explicit WrinkleMaskPolishing(WrinkleMaskPolishingCfg cfg);

  auto ComputeWaypoints(const PolishingReq& req) -> PolishingRes override;
  auto ComputeBlindSpotWaypoints(const SeatSpec& seat) -> PolishingRes override;

 private:
  WrinkleMaskPolishingCfg cfg_;
};

}
