#pragma once

#include <functional>
#include <memory>
#include <mutex>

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

class VisionControllerV1 final : public IVisionController {
 public:
  using CameraCompleteCallback       = std::function<void(ClientResponse<CaptureResponse>)>;
  using SegmentationCompleteCallback = std::function<void(ClientResponse<SegmentationResponse>)>;
  using PolishingCompleteCallback    = std::function<void(ClientResponse<PolishingResponse>)>;

  VisionControllerV1(std::shared_ptr<IFrameManager>       frame_mgr,
                     std::shared_ptr<ICameraClient>       cam_client,
                     std::shared_ptr<ISegmentationClient> seg_client,
                     std::shared_ptr<IPolishingClient>    polish_client);
  ~VisionControllerV1() override = default;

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

  auto RunCameraStage(const CaptureRequest&  req,
                      CameraCompleteCallback on_complete) -> void;
  auto RunSegmentationStage(const SegmentationRequest&   req,
                            SegmentationCompleteCallback on_complete) -> void;
  auto RunPolishingStage(const PolishingRequest&   req,
                         PolishingCompleteCallback on_complete) -> void;

 private:
  std::shared_ptr<ICameraClient>       cam_client_;
  std::shared_ptr<ISegmentationClient> seg_client_;
  std::shared_ptr<IPolishingClient>    polish_client_;

  std::mutex mtx_;
  SeatInfo   active_seat_;
};

} // namespace vision
