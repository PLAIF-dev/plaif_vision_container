#pragma once

#include <cstdint>
#include <functional>

#include "coordinator/interface/dto/route-result.h"
#include "coordinator/interface/dto/seat-info.h"
#include "coordinator/interface/dto/stage.h"

namespace vision {

using GoalId = std::uint64_t;

class IVisionController {
 public:
  using FeedbackCallback = std::function<void(Stage)>;
  using CompletionCallback = std::function<void(const RouteResult&)>;

  virtual ~IVisionController() = default;

  virtual auto Initialize() -> bool = 0;
  virtual auto Deinitialize() -> void = 0;

  virtual auto TryAcceptGoal(GoalId          goal_id,
                             const SeatInfo& seat) -> bool = 0;

  virtual auto StartGoal(GoalId             goal_id,
                         FeedbackCallback   on_feedback,
                         CompletionCallback on_complete) -> void = 0;

  virtual auto CancelGoal(GoalId goal_id) -> bool = 0;
};

} // namespace vision
