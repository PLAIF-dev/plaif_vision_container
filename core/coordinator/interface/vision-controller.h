#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "coordinator/interface/dto/seat-info.h"

namespace vision {

using GoalId = std::uint64_t;

enum class Stage : std::uint8_t {
  kCapture = 1,
  kSegmentation = 2,
  kPolishing = 3,
};

enum class ActionResult : std::uint8_t {
  kSucceeded = 0,
  kCanceled = 1,
  kAborted = 2,
};

struct CellRoute final {
  std::string cell;
  std::string route_json;
};

struct RouteResult final {
  ActionResult           res{ActionResult::kSucceeded};
  std::uint8_t           err_code{0};
  std::vector<CellRoute> routes;
};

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
