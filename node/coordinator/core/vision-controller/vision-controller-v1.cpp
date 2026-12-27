#include "vision-controller/vision-controller-v1.h"

namespace vision {

VisionControllerV1::VisionControllerV1(std::shared_ptr<IFrameManager>       frame_mgr,
                                       std::shared_ptr<ICameraClient>       cam_client,
                                       std::shared_ptr<ISegmentationClient> seg_client,
                                       std::shared_ptr<IPolishingClient>    polish_client) {}

VisionControllerV1::~VisionControllerV1() {}

auto VisionControllerV1::Initialize() -> bool {}

auto VisionControllerV1::Deinitialize() -> void {}

auto VisionControllerV1::TryAcceptGoal(GoalId          goal_id,
                                       const SeatInfo& seat) -> bool {}

auto VisionControllerV1::StartGoal(GoalId             goal_id,
                                   FeedbackCallback   on_feedback,
                                   CompletionCallback on_complete) -> void {}

auto VisionControllerV1::CancelGoal(GoalId goal_id) -> bool {}

} // namespace vision
