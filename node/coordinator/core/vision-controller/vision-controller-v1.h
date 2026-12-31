#pragma once

#include <cstdint>
#include <memory>
#include <mutex>

#include "camera-client.h"
#include "frame-manager.h"
#include "polishing-client.h"
#include "segmentation-client.h"
#include "vision-controller.h"

namespace vision {

class VisionControllerV1 final : public IVisionController {
 public:
  VisionControllerV1(std::shared_ptr<IFrameManager>       frame_mgr,
                     std::shared_ptr<ICameraClient>       cam_client,
                     std::shared_ptr<ISegmentationClient> seg_client,
                     std::shared_ptr<IPolishingClient>    polish_client);
  ~VisionControllerV1() override;

  VisionControllerV1(const VisionControllerV1&)                    = delete;
  auto operator=(const VisionControllerV1&) -> VisionControllerV1& = delete;
  VisionControllerV1(VisionControllerV1&&)                         = delete;
  auto operator=(VisionControllerV1&&) -> VisionControllerV1&      = delete;

  auto Initialize() -> bool override;
  auto Deinitialize() -> void override;

  auto TryAcceptGoal(GoalId          goal_id,
                     const SeatInfo& seat) -> bool override;

  auto StartGoal(GoalId             goal_id,
                 FeedbackCallback   on_feedback,
                 CompletionCallback on_complete) -> void override;

  auto CancelGoal(GoalId goal_id) -> bool override;

 private:
  static constexpr std::uint8_t kErrVisionNotInitialized = 43u;

  enum class State : std::uint8_t {
    kUninitialized = 0,
    kIdle          = 1,
    kReserved      = 2,
  };

  std::shared_ptr<IFrameManager> frame_mgr_;

  std::shared_ptr<ICameraClient>       cam_client_;
  std::shared_ptr<ISegmentationClient> seg_client_;
  std::shared_ptr<IPolishingClient>    polish_client_;

  std::mutex mtx_;
  State      state_{State::kUninitialized};
  GoalId     active_goal_id_{0};
  SeatInfo   active_seat_;
};

} // namespace vision
