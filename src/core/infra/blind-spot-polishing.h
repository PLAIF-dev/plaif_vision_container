#pragma once

#include <plaif_vision_container/interface/i-polishing.h>

#include <string>
#include <vector>

namespace plaif_vision_container {

class BlindSpotPolishing final : public IPolishing {
 public:
  explicit BlindSpotPolishing(std::vector<std::string> cell_names);
  ~BlindSpotPolishing() override = default;

  auto ComputeWaypoints(const PolishingReq& req) -> PolishingRes override;
  auto ComputeBlindSpotWaypoints(const SeatSpec& seat) -> PolishingRes override;

 private:
  std::vector<std::string> cell_names_;
};

}
