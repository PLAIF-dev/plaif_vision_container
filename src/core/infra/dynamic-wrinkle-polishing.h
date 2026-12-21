#pragma once

#include <plaif_vision_container/interface/i-polishing.h>

#include <string>
#include <vector>

namespace plaif_vision_container {

class DynamicWrinklePolishing final : public IPolishing {
 public:
  explicit DynamicWrinklePolishing(std::vector<std::string> cell_names);
  ~DynamicWrinklePolishing() override = default;

  auto ComputeWaypoints(const PolishingReq& req) -> PolishingRes override;
  auto ComputeBlindSpotWaypoints(const SeatSpec& seat) -> PolishingRes override;

 private:
  std::vector<std::string> cell_names_;
};

}
