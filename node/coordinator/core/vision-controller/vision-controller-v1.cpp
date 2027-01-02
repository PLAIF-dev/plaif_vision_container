#include "vision-controller/vision-controller-v1.h"

#include <plaif_logger/logger.h>

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>

#include "vision-controller/vision-controller-v1-impl.h"

namespace vision {

namespace {

constexpr std::uint8_t kErrCameraUnavailable = 10u;
constexpr std::uint8_t kErrSegUnavailable    = 20u;
constexpr std::uint8_t kErrPolishUnavailable = 30u;
constexpr std::uint8_t kErrShmError          = 41u;
constexpr std::int64_t kPayloadSizeTimeoutMs = 5000;

class FrameReleaseGuard final {
 public:
  explicit FrameReleaseGuard(IFrameManager& frame_mgr)
      : frame_mgr_(frame_mgr) {}

  ~FrameReleaseGuard() { frame_mgr_.Release(); }

  FrameReleaseGuard(const FrameReleaseGuard&)                    = delete;
  auto operator=(const FrameReleaseGuard&) -> FrameReleaseGuard& = delete;
  FrameReleaseGuard(FrameReleaseGuard&&)                         = delete;
  auto operator=(FrameReleaseGuard&&) -> FrameReleaseGuard&      = delete;

 private:
  IFrameManager& frame_mgr_;
};

} // namespace

VisionControllerV1::Impl::Impl(std::shared_ptr<IFrameManager>       frame_mgr,
                               std::shared_ptr<ICameraClient>       cam_client,
                               std::shared_ptr<ISegmentationClient> seg_client,
                               std::shared_ptr<IPolishingClient>    pol_client)
    : frame_mgr_(std::move(frame_mgr)),
      cam_client_(std::move(cam_client)),
      seg_client_(std::move(seg_client)),
      pol_client_(std::move(pol_client)) {}

auto VisionControllerV1::Impl::Initialize() -> bool {
  if (!frame_mgr_ || !cam_client_ || !seg_client_) {
    LogError("VisionControllerV1 초기화 실패 : 필수 의존성 누락");
    return false;
  }

  LogInfo("VisionControllerV1 초기화 : camera payload size 요청");
  const auto cam_size = cam_client_->QueryPayloadSize(CapturePayloadSizeRequest{}, kPayloadSizeTimeoutMs);
  if (cam_size.status != ResponseStatus::kOk || !cam_size.resp.has_value() || cam_size.resp->err_code != 0u || cam_size.resp->bytes == 0u) {
    LogError("VisionControllerV1 초기화 실패 : camera payload size 조회 실패");
    return false;
  }

  LogInfo("VisionControllerV1 초기화 : segmentation payload size 요청");
  const auto mask_size = seg_client_->QueryPayloadSize(MaskPayloadSizeRequest{}, kPayloadSizeTimeoutMs);
  if (mask_size.status != ResponseStatus::kOk || !mask_size.resp.has_value() || mask_size.resp->err_code != 0u || mask_size.resp->bytes == 0u) {
    LogError("VisionControllerV1 초기화 실패 : segmentation payload size 조회 실패");
    return false;
  }

  if (!frame_mgr_->Initialize(cam_size.resp->bytes, mask_size.resp->bytes)) {
    LogError("VisionControllerV1 초기화 실패 : FrameManager 초기화 실패 (capture_bytes {}, mask_bytes {})", cam_size.resp->bytes, mask_size.resp->bytes);
    return false;
  }

  LogInfo("VisionControllerV1 초기화 완료 : capture_bytes {}, mask_bytes {}", cam_size.resp->bytes, mask_size.resp->bytes);

  return true;
}

auto VisionControllerV1::Impl::Deinitialize() -> void {
  if (frame_mgr_) {
    frame_mgr_->Deinitialize();
  }
}

auto VisionControllerV1::Impl::TryAcceptGoal(GoalId,
                                             const SeatInfo& seat) -> bool {
  std::lock_guard<std::mutex> lock(mtx_);
  active_seat_ = seat;
  return true;
}

auto VisionControllerV1::Impl::StartGoal(GoalId,
                                         FeedbackCallback   on_feedback,
                                         CompletionCallback on_complete) -> void {
  SeatInfo seat;
  {
    std::lock_guard<std::mutex> lock(mtx_);
    seat = active_seat_;
  }

  RouteResult res;
  res.res = ActionResult::kSucceeded;

  if (!frame_mgr_) {
    LogError("VisionControllerV1 goal 실패 : FrameManager 없음 (seat_id {})", seat.seat_id);
    res.err_code = kErrShmError;
    if (on_complete) {
      on_complete(res);
    }
    return;
  }

  const auto frame = frame_mgr_->Acquire();
  if (!frame.has_value()) {
    LogError("VisionControllerV1 goal 실패 : 프레임 획득 실패 (seat_id {})", seat.seat_id);
    res.err_code = kErrShmError;
    if (on_complete) {
      on_complete(res);
    }
    return;
  }

  {
    FrameReleaseGuard release_guard(*frame_mgr_);

    do {
      if (on_feedback) {
        on_feedback(Stage::kCapture);
      }
      ClientResponse<CaptureResponse> cap_resp;
      RunCameraStage(CaptureRequest{seat.seat_id, frame->cap}, cap_resp);
      if (cap_resp.status != ResponseStatus::kOk || !cap_resp.resp.has_value()) {
        res.err_code = kErrCameraUnavailable;
        break;
      }
      if (cap_resp.resp->err_code != 0u) {
        res.err_code = cap_resp.resp->err_code;
        break;
      }

      if (on_feedback) {
        on_feedback(Stage::kSegmentation);
      }
      ClientResponse<SegmentationResponse> seg_resp;
      RunSegmentationStage(SegmentationRequest{seat.seat_id, frame->cap, frame->mask}, seg_resp);
      if (seg_resp.status != ResponseStatus::kOk || !seg_resp.resp.has_value()) {
        res.err_code = kErrSegUnavailable;
        break;
      }
      if (seg_resp.resp->err_code != 0u) {
        res.err_code = seg_resp.resp->err_code;
        break;
      }

      if (on_feedback) {
        on_feedback(Stage::kPolishing);
      }
      ClientResponse<PolishingResponse> pol_resp;
      RunPolishingStage(PolishingRequest{seat, frame->cap, frame->mask}, pol_resp);
      if (pol_resp.status != ResponseStatus::kOk || !pol_resp.resp.has_value()) {
        res.err_code = kErrPolishUnavailable;
        break;
      }
      res.err_code = pol_resp.resp->err_code;
      res.routes   = std::move(pol_resp.resp->routes);
    } while (false);
  }

  if (on_complete) {
    on_complete(res);
  }
}

auto VisionControllerV1::Impl::CancelGoal(GoalId) -> bool { return false; }

auto VisionControllerV1::Impl::RunCameraStage(const CaptureRequest&            req,
                                              ClientResponse<CaptureResponse>& resp) -> void {
  if (!cam_client_) {
    resp = ClientResponse<CaptureResponse>{ResponseStatus::kUnavailable, std::nullopt};
    return;
  }
  LogInfo("VisionControllerV1 Stage 1 (camera) 요청 : seat_id {}", req.seat_id);
  resp = cam_client_->RequestCapture(req);
}

auto VisionControllerV1::Impl::RunSegmentationStage(const SegmentationRequest&            req,
                                                    ClientResponse<SegmentationResponse>& resp) -> void {
  if (!seg_client_) {
    resp = ClientResponse<SegmentationResponse>{ResponseStatus::kUnavailable, std::nullopt};
    return;
  }
  LogInfo("VisionControllerV1 Stage 2 (segmentation) 요청 : seat_id {}", req.seat_id);
  resp = seg_client_->RequestSegmentation(req);
}

auto VisionControllerV1::Impl::RunPolishingStage(const PolishingRequest&            req,
                                                 ClientResponse<PolishingResponse>& resp) -> void {
  if (!pol_client_) {
    resp = ClientResponse<PolishingResponse>{ResponseStatus::kUnavailable, std::nullopt};
    return;
  }
  LogInfo("VisionControllerV1 Stage 3 (polishing) 요청 : seat_id {}", req.seat.seat_id);
  resp = pol_client_->RequestPolishing(req);
}

VisionControllerV1::VisionControllerV1(std::shared_ptr<IFrameManager>       frame_mgr,
                                       std::shared_ptr<ICameraClient>       cam_client,
                                       std::shared_ptr<ISegmentationClient> seg_client,
                                       std::shared_ptr<IPolishingClient>    pol_client)
    : impl_(std::make_unique<Impl>(std::move(frame_mgr),
                                   std::move(cam_client),
                                   std::move(seg_client),
                                   std::move(pol_client))) {}

VisionControllerV1::~VisionControllerV1() = default;

auto VisionControllerV1::Initialize() -> bool { return impl_->Initialize(); }

auto VisionControllerV1::Deinitialize() -> void { impl_->Deinitialize(); }

auto VisionControllerV1::TryAcceptGoal(GoalId          goal_id,
                                       const SeatInfo& seat) -> bool {
  return impl_->TryAcceptGoal(goal_id, seat);
}

auto VisionControllerV1::StartGoal(GoalId             goal_id,
                                   FeedbackCallback   on_feedback,
                                   CompletionCallback on_complete) -> void {
  impl_->StartGoal(goal_id, std::move(on_feedback), std::move(on_complete));
}

auto VisionControllerV1::CancelGoal(GoalId goal_id) -> bool { return impl_->CancelGoal(goal_id); }

auto VisionControllerV1::RunCameraStage(const CaptureRequest&            req,
                                        ClientResponse<CaptureResponse>& resp) -> void {
  impl_->RunCameraStage(req, resp);
}

auto VisionControllerV1::RunSegmentationStage(const SegmentationRequest&            req,
                                              ClientResponse<SegmentationResponse>& resp) -> void {
  impl_->RunSegmentationStage(req, resp);
}

auto VisionControllerV1::RunPolishingStage(const PolishingRequest&            req,
                                           ClientResponse<PolishingResponse>& resp) -> void {
  impl_->RunPolishingStage(req, resp);
}

} // namespace vision
