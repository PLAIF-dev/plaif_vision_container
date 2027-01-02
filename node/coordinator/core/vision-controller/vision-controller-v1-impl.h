#pragma once

#include <memory>
#include <mutex>

#include "vision-controller/vision-controller-v1.h"

namespace vision {

class VisionControllerV1::Impl final {
 public:
  Impl(std::shared_ptr<IFrameManager>       frame_mgr,
       std::shared_ptr<ICameraClient>       cam_client,
       std::shared_ptr<ISegmentationClient> seg_client,
       std::shared_ptr<IPolishingClient>    pol_client);

  auto Initialize() -> bool;
  auto Deinitialize() -> void;

  auto TryAcceptGoal(GoalId          goal_id,
                     const SeatInfo& seat) -> bool;

  auto StartGoal(GoalId             goal_id,
                 FeedbackCallback   on_feedback,
                 CompletionCallback on_complete) -> void;

  auto CancelGoal(GoalId goal_id) -> bool;

  auto RunCameraStage(const CaptureRequest&            req,
                      ClientResponse<CaptureResponse>& resp) -> void;
  auto RunSegmentationStage(const SegmentationRequest&            req,
                            ClientResponse<SegmentationResponse>& resp) -> void;
  auto RunPolishingStage(const PolishingRequest&            req,
                         ClientResponse<PolishingResponse>& resp) -> void;

 private:
  std::shared_ptr<IFrameManager>       frame_mgr_;
  std::shared_ptr<ICameraClient>       cam_client_;
  std::shared_ptr<ISegmentationClient> seg_client_;
  std::shared_ptr<IPolishingClient>    pol_client_;

  std::mutex mtx_;
  SeatInfo   active_seat_;
};

} // namespace vision
