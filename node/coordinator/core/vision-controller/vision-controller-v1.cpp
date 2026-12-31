#include "vision-controller/vision-controller-v1.h"

#include <plaif_logger/logger.h>

#include <utility>

namespace vision {

VisionControllerV1::VisionControllerV1(std::shared_ptr<IFrameManager>       frame_mgr,
                                       std::shared_ptr<ICameraClient>       cam_client,
                                       std::shared_ptr<ISegmentationClient> seg_client,
                                       std::shared_ptr<IPolishingClient>    polish_client)
    : frame_mgr_(std::move(frame_mgr)),
      cam_client_(std::move(cam_client)),
      seg_client_(std::move(seg_client)),
      polish_client_(std::move(polish_client)) {}

VisionControllerV1::~VisionControllerV1() { Deinitialize(); }

auto VisionControllerV1::Initialize() -> bool {
  {
    std::lock_guard<std::mutex> lock(mtx_);
    if (state_ != State::kUninitialized) {
      return false;
    }
    state_          = State::kIdle;
    active_goal_id_ = 0;
    active_seat_    = SeatInfo{};
  }
  if (!frame_mgr_ || !cam_client_ || !seg_client_ || !polish_client_) {
    LogWarning("VisionControllerV1 초기화 완료 (내부 클라이언트 미연결, 요청 시 error_code {} 반환)",
               static_cast<unsigned>(kErrVisionNotInitialized));
  } else {
    LogInfo("VisionControllerV1 초기화 완료");
  }
  return true;
}

auto VisionControllerV1::Deinitialize() -> void {
  bool was_initialized = false;
  {
    std::lock_guard<std::mutex> lock(mtx_);
    was_initialized = (state_ != State::kUninitialized);
    state_          = State::kUninitialized;
    active_goal_id_ = 0;
    active_seat_    = SeatInfo{};
  }
  if (!was_initialized) {
    return;
  }
  if (frame_mgr_) {
    frame_mgr_->Deinitialize();
  }
  LogInfo("VisionControllerV1 종료");
}

auto VisionControllerV1::TryAcceptGoal(GoalId          goal_id,
                                       const SeatInfo& seat) -> bool {
  std::lock_guard<std::mutex> lock(mtx_);
  if (state_ != State::kIdle) {
    return false;
  }
  state_          = State::kReserved;
  active_goal_id_ = goal_id;
  active_seat_    = seat;
  return true;
}

auto VisionControllerV1::StartGoal(GoalId goal_id,
                                   FeedbackCallback,
                                   CompletionCallback on_complete) -> void {
  SeatInfo seat;
  {
    std::lock_guard<std::mutex> lock(mtx_);
    if (state_ != State::kReserved || active_goal_id_ != goal_id) {
      return;
    }
    seat            = active_seat_;
    state_          = State::kIdle;
    active_goal_id_ = 0;
    active_seat_    = SeatInfo{};
  }
  LogWarning("VisionControllerV1 요청 처리 불가 : goal_id {}, seat_id {} (내부 클라이언트 미연결, error_code {})",
             goal_id,
             seat.seat_id,
             static_cast<unsigned>(kErrVisionNotInitialized));
  if (on_complete) {
    RouteResult res;
    res.res      = ActionResult::kSucceeded;
    res.err_code = kErrVisionNotInitialized;
    on_complete(res);
  }
}

auto VisionControllerV1::CancelGoal(GoalId) -> bool { return false; }

} // namespace vision
