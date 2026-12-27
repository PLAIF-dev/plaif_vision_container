#pragma once

#include <memory>

#include "interface/camera-client.h"
#include "interface/frame-manager.h"
#include "interface/polishing-client.h"
#include "interface/segmentation-client.h"
#include "interface/vision-controller.h"

namespace vision {

class VisionControllerV1 final : public IVisionController {
 public:
  VisionControllerV1(std::shared_ptr<IFrameManager>       frame_mgr,
                     std::shared_ptr<ICameraClient>       cam_client,
                     std::shared_ptr<ISegmentationClient> seg_client,
                     std::shared_ptr<IPolishingClient>    polish_client);
  ~VisionControllerV1() override;

  VisionControllerV1(const VisionControllerV1&) = delete;
  auto operator=(const VisionControllerV1&) -> VisionControllerV1& = delete;
  VisionControllerV1(VisionControllerV1&&) = delete;
  auto operator=(VisionControllerV1&&) -> VisionControllerV1& = delete;

  auto Initialize() -> bool override;
  auto Deinitialize() -> void override;

  auto TryAcceptGoal(GoalId          goal_id,
                     const SeatInfo& seat) -> bool override;

  auto StartGoal(GoalId             goal_id,
                 FeedbackCallback   on_feedback,
                 CompletionCallback on_complete) -> void override;

  auto CancelGoal(GoalId goal_id) -> bool override;

 private:
  std::shared_ptr<IFrameManager> frame_mgr_;

  std::shared_ptr<ICameraClient>       cam_client_;
  std::shared_ptr<ISegmentationClient> seg_client_;
  std::shared_ptr<IPolishingClient>    polish_client_;
};

} // namespace vision
