#pragma once

#include "controller-asset.h"
#include "geometry.h"
#include "motion-plan.h"

namespace vision::polishing {

class IMotionTimeLaw {
 public:
  virtual ~IMotionTimeLaw() = default;

  [[nodiscard]] virtual auto EstimateMoveLDuration(const ArmAsset& arm,
                                                   const Joints6d& start_joints_deg,
                                                   const MoveLOp&  op) const -> double = 0;
};

} // namespace vision::polishing
