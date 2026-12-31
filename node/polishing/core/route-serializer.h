#pragma once

#include <cstdint>
#include <string>

#include "motion-plan.h"
#include "polishing-error.h"

namespace vision::polishing {

struct SerializedRouteResult final {
  PolishingStatus status{};
  std::string     route_json;
};

class IRouteSerializer {
 public:
  virtual ~IRouteSerializer() = default;

  [[nodiscard]] virtual auto Serialize(const CellPlan& plan,
                                       std::uint64_t   goal_id) -> SerializedRouteResult = 0;
};

} // namespace vision::polishing
