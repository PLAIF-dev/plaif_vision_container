#pragma once

#include <memory>

#include "camera-client.h"
#include "capture.h"
#include "client-response.h"
#include "frame-manager.h"
#include "polishing-client.h"
#include "polishing.h"
#include "seat-info.h"
#include "segmentation-client.h"
#include "segmentation.h"
#include "vision-controller.h"

namespace vision {

struct VisionControllerV1Impl;

class VisionControllerV1 final : public IVisionController {
 public:
  VisionControllerV1(std::shared_ptr<IFrameManager>       frame_mgr,
                     std::shared_ptr<ICameraClient>       cam_client,
                     std::shared_ptr<ISegmentationClient> seg_client,
                     std::shared_ptr<IPolishingClient>    pol_client);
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

  auto RunCameraStage(const CaptureRequest&            req,
                      ClientResponse<CaptureResponse>& resp) -> void;
  auto RunSegmentationStage(const SegmentationRequest&            req,
                            ClientResponse<SegmentationResponse>& resp) -> void;
  auto RunPolishingStage(const PolishingRequest&            req,
                         ClientResponse<PolishingResponse>& resp) -> void;

 private:
  std::shared_ptr<VisionControllerV1Impl> impl_;
};

} // namespace vision
