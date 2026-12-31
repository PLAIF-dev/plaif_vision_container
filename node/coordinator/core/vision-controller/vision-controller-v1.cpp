#include "vision-controller/vision-controller-v1.h"

#include <plaif_logger/logger.h>

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>

namespace vision {

namespace {

constexpr std::uint8_t kErrCameraUnavailable = 10u;
constexpr std::uint8_t kErrSegUnavailable    = 20u;
constexpr std::uint8_t kErrPolishUnavailable = 30u;

} // namespace

VisionControllerV1::VisionControllerV1(std::shared_ptr<IFrameManager>,
                                       std::shared_ptr<ICameraClient>       cam_client,
                                       std::shared_ptr<ISegmentationClient> seg_client,
                                       std::shared_ptr<IPolishingClient>    polish_client)
    : cam_client_(std::move(cam_client)),
      seg_client_(std::move(seg_client)),
      polish_client_(std::move(polish_client)) {}

auto VisionControllerV1::Initialize() -> bool { return true; }

auto VisionControllerV1::Deinitialize() -> void {}

auto VisionControllerV1::TryAcceptGoal(GoalId,
                                       const SeatInfo& seat) -> bool {
  std::lock_guard<std::mutex> lock(mtx_);
  active_seat_ = seat;
  return true;
}

auto VisionControllerV1::StartGoal(GoalId,
                                   FeedbackCallback   on_feedback,
                                   CompletionCallback on_complete) -> void {
  SeatInfo seat;
  {
    std::lock_guard<std::mutex> lock(mtx_);
    seat = active_seat_;
  }

  RouteResult res;
  res.res = ActionResult::kSucceeded;

  if (on_feedback) {
    on_feedback(Stage::kCapture);
  }
  const auto cap_resp = RunCameraStage(CaptureRequest{seat.seat_id, CaptureHandle{}});
  if (cap_resp.status != ResponseStatus::kOk || !cap_resp.resp.has_value()) {
    res.err_code = kErrCameraUnavailable;
    if (on_complete) {
      on_complete(res);
    }
    return;
  }
  if (cap_resp.resp->err_code != 0u) {
    res.err_code = cap_resp.resp->err_code;
    if (on_complete) {
      on_complete(res);
    }
    return;
  }

  if (on_feedback) {
    on_feedback(Stage::kSegmentation);
  }
  const auto seg_resp = RunSegmentationStage(SegmentationRequest{seat.seat_id, CaptureHandle{}, MaskHandle{}});
  if (seg_resp.status != ResponseStatus::kOk || !seg_resp.resp.has_value()) {
    res.err_code = kErrSegUnavailable;
    if (on_complete) {
      on_complete(res);
    }
    return;
  }
  if (seg_resp.resp->err_code != 0u) {
    res.err_code = seg_resp.resp->err_code;
    if (on_complete) {
      on_complete(res);
    }
    return;
  }

  if (on_feedback) {
    on_feedback(Stage::kPolishing);
  }
  auto polish_resp = RunPolishingStage(PolishingRequest{seat, CaptureHandle{}, MaskHandle{}});
  if (polish_resp.status != ResponseStatus::kOk || !polish_resp.resp.has_value()) {
    res.err_code = kErrPolishUnavailable;
    if (on_complete) {
      on_complete(res);
    }
    return;
  }
  res.err_code = polish_resp.resp->err_code;
  res.routes   = std::move(polish_resp.resp->routes);
  if (on_complete) {
    on_complete(res);
  }
}

auto VisionControllerV1::CancelGoal(GoalId) -> bool { return false; }

auto VisionControllerV1::RunCameraStage(const CaptureRequest& req) -> ClientResponse<CaptureResponse> {
  if (!cam_client_) {
    return ClientResponse<CaptureResponse>{ResponseStatus::kUnavailable, std::nullopt};
  }
  LogInfo("VisionControllerV1 Stage 1 (camera) 요청 : seat_id {}", req.seat_id);
  return cam_client_->RequestCapture(req);
}

auto VisionControllerV1::RunSegmentationStage(const SegmentationRequest& req) -> ClientResponse<SegmentationResponse> {
  if (!seg_client_) {
    return ClientResponse<SegmentationResponse>{ResponseStatus::kUnavailable, std::nullopt};
  }
  LogInfo("VisionControllerV1 Stage 2 (segmentation) 요청 : seat_id {}", req.seat_id);
  return seg_client_->RequestSegmentation(req);
}

auto VisionControllerV1::RunPolishingStage(const PolishingRequest& req) -> ClientResponse<PolishingResponse> {
  if (!polish_client_) {
    return ClientResponse<PolishingResponse>{ResponseStatus::kUnavailable, std::nullopt};
  }
  LogInfo("VisionControllerV1 Stage 3 (polishing) 요청 : seat_id {}", req.seat.seat_id);
  return polish_client_->RequestPolishing(req);
}

} // namespace vision
