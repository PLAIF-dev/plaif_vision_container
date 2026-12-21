#include <plaif_logger/logger.h>
#include <plaif_vision_container/vision-session.h>

#include <atomic>
#include <cstddef>
#include <mutex>
#include <utility>
#include <vector>

#include "domain/waypoint-route-serializer.h"

namespace plaif_vision_container {

namespace {

auto IsCameraGpuFault(sw_zivid_camera::ZividCamErr err) noexcept -> bool { return err == sw_zivid_camera::ZividCamErr::kCudaFault || err == sw_zivid_camera::ZividCamErr::kCaptureFailed; }

auto IsSegGpuFault(sw_segmentation::SegErr err) noexcept -> bool { return err == sw_segmentation::SegErr::kGpuFault || err == sw_segmentation::SegErr::kInferFailed; }

}

class VisionSessionImpl final {
 public:
  VisionSessionImpl(VisionSessionCfg cfg,
                    std::shared_ptr<sw_zivid_camera::IZividCamera> camera,
                    std::shared_ptr<sw_segmentation::IWrinkleSegmenter> segmenter,
                    std::shared_ptr<IPolishing> polisher,
                    std::shared_ptr<IArtifactWriter> artifact_writer)
      : cfg_(std::move(cfg)),
        camera_(std::move(camera)),
        segmenter_(std::move(segmenter)),
        polisher_(std::move(polisher)),
        artifact_writer_(std::move(artifact_writer)) {
    const std::size_t px_cnt = (cfg_.frame_width > 0 && cfg_.frame_height > 0) ? static_cast<std::size_t>(cfg_.frame_width) * static_cast<std::size_t>(cfg_.frame_height) : 0U;
    rgb_buf_.assign(px_cnt * 3U, 0U);
    normal_buf_.assign(px_cnt * 3U, 0.0F);
    snr_buf_.assign(px_cnt, 0.0F);
    mask_buf_.assign(px_cnt, 0U);
  }

  auto State() const noexcept -> VisionSessionState {
    std::lock_guard<std::mutex> lock(mtx_);
    return state_;
  }

  auto RequestCancel() noexcept -> void {
    std::lock_guard<std::mutex> lock(mtx_);
    cancel_requested_.store(true, std::memory_order_release);
  }

  auto ClearCancel() noexcept -> void {
    std::lock_guard<std::mutex> lock(mtx_);
    cancel_requested_.store(false, std::memory_order_release);
  }

  auto ExecuteGoal(const SeatSpec& seat,
                   IStageReporter& stage_reporter) -> VisionRequestOutcome {
    VisionRequestOutcome outcome{};
    {
      std::lock_guard<std::mutex> lock(mtx_);
      if (state_ == VisionSessionState::kFaultRestartPending) {
        outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kGpuFaultFallback);
        outcome.restart_container = true;
        outcome.fault_location = "session";
        outcome.fault_detail = "container restart pending after gpu fault";
        LogError("[VisionSession Output] rejected seat_id={} reason=fault_restart_pending error_code={}", seat.seat_id, outcome.error_code);
        return outcome;
      }
      if (state_ != VisionSessionState::kIdle) {
        outcome.rejected_busy = true;
        outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kBusyRejected);
        outcome.fault_location = "session";
        outcome.fault_detail = "vision session busy";
        LogWarning("[VisionSession Output] rejected seat_id={} reason=busy error_code={}", seat.seat_id, outcome.error_code);
        return outcome;
      }
      if (seat.seat_id.empty()) {
        outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kInvalidSeatSpec);
        outcome.fault_location = "session";
        outcome.fault_detail = "seat_id is empty";
        LogError("[VisionSession Input] invalid empty seat_id -> error_code={}", outcome.error_code);
        return outcome;
      }
      state_ = VisionSessionState::kCapturing;
    }

    struct ExitGuard final {
      VisionSessionImpl& self;
      bool committed{false};
      ~ExitGuard() {
        if (!committed) {
          self.FinishToIdleAndClearCancel();
        }
      }
    } guard{*this, false};

    LogInfo("[VisionSession Input] seat_id={} model={} drive_type={} side={} material={} frame={}x{}", seat.seat_id, seat.model, seat.drive_type, seat.side, seat.material, cfg_.frame_width,
            cfg_.frame_height);

    if (camera_ == nullptr || segmenter_ == nullptr || polisher_ == nullptr) {
      FinishToIdleAndClearCancel();
      guard.committed = true;
      outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kPolishingFailed);
      outcome.fault_location = "session";
      outcome.fault_detail = "missing vision session dependency";
      LogError("[VisionSession Output] seat_id={} error_code={} detail={}", seat.seat_id, outcome.error_code, outcome.fault_detail);
      return outcome;
    }

    if (IsCancelRequested()) {
      return HandleCancelled(seat, "before_capture");
    }

    ReportStage(seat, stage_reporter, VisionStage::kCapture);
    sw_zivid_camera::ZividFrameBuf frame_buf{rgb_buf_.data(), rgb_buf_.size(), normal_buf_.data(), normal_buf_.size(), snr_buf_.data(), snr_buf_.size()};
    const auto cap_res = camera_->Capture(sw_zivid_camera::ZividCaptureReq{cfg_.settings_yml_path}, frame_buf);
    if (cap_res.err != sw_zivid_camera::ZividCamErr::kOk) {
      if (IsCameraGpuFault(cap_res.err)) {
        return HandleGpuFault(seat, stage_reporter, "capture", cap_res.detail);
      }
      FinishToIdleAndClearCancel();
      guard.committed = true;
      outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kCaptureFailed);
      outcome.fault_location = "capture";
      outcome.fault_detail = cap_res.detail;
      LogError("[VisionSession Output] seat_id={} error_code={} location=capture detail={}", seat.seat_id, outcome.error_code, outcome.fault_detail);
      return outcome;
    }

    if (IsCancelRequested()) {
      return HandleCancelled(seat, "after_capture");
    }

    SetState(VisionSessionState::kSegmenting);
    ReportStage(seat, stage_reporter, VisionStage::kWrinkleDetect);
    const sw_segmentation::NormalSnrView norm_snr{normal_buf_.data(), normal_buf_.size(), snr_buf_.data(), snr_buf_.size(), cfg_.frame_width, cfg_.frame_height};
    sw_segmentation::MaskBuf mask_out{mask_buf_.data(), mask_buf_.size(), cfg_.frame_width, cfg_.frame_height};
    const auto seg_st = segmenter_->Segment(norm_snr, cfg_.seg_params, mask_out);
    if (seg_st.err != sw_segmentation::SegErr::kOk) {
      if (IsSegGpuFault(seg_st.err)) {
        return HandleGpuFault(seat, stage_reporter, "segmentation", seg_st.detail);
      }
      FinishToIdleAndClearCancel();
      guard.committed = true;
      outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kSegmentationFailed);
      outcome.fault_location = "segmentation";
      outcome.fault_detail = seg_st.detail;
      LogError("[VisionSession Output] seat_id={} error_code={} location=segmentation detail={}", seat.seat_id, outcome.error_code, outcome.fault_detail);
      return outcome;
    }

    if (IsCancelRequested()) {
      return HandleCancelled(seat, "after_segmentation");
    }

    SetState(VisionSessionState::kPolishing);
    ReportStage(seat, stage_reporter, VisionStage::kRouteCalc);
    const PolishingReq polish_req{seat, WrinkleMaskView{mask_buf_.data(), cfg_.frame_width, cfg_.frame_height, cfg_.frame_width}};
    const auto polish_res = polisher_->ComputeWaypoints(polish_req);
    if (polish_res.err != PolishingErr::kOk) {
      FinishToIdleAndClearCancel();
      guard.committed = true;
      outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kPolishingFailed);
      outcome.fault_location = "polishing";
      outcome.fault_detail = polish_res.detail;
      LogError("[VisionSession Output] seat_id={} error_code={} location=polishing detail={}", seat.seat_id, outcome.error_code, outcome.fault_detail);
      return outcome;
    }

    if (IsCancelRequested()) {
      return HandleCancelled(seat, "after_polishing");
    }

    const auto ser_res = SerializeCellWaypointPlans(seat, cfg_.cell_names, polish_res.cell_plans, "wrinkle_waypoints", cfg_.max_route_bytes);
    outcome.routes = ser_res.routes;
    if (ser_res.err != VisionAlarmCode::kOk) {
      outcome.error_code = static_cast<std::uint8_t>(ser_res.err);
      outcome.fault_location = "serialization";
      outcome.fault_detail = ser_res.detail;
      LogError("[VisionSession Output] seat_id={} error_code={} location=serialization detail={}", seat.seat_id, outcome.error_code, outcome.fault_detail);
    }

    if (artifact_writer_ != nullptr) {
      const ArtifactBundleView bundle{
          seat.seat_id, rgb_buf_.data(), rgb_buf_.size(), mask_buf_.data(), mask_buf_.size(), cfg_.frame_width, cfg_.frame_height, &polish_res.overlay_marks,
      };
      if (!artifact_writer_->WriteSeatArtifacts(bundle) && outcome.error_code == 0U) {
        outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kArtifactWriteFailed);
        outcome.fault_location = "artifact";
        outcome.fault_detail = "failed writing seat artifacts";
        LogError("[VisionSession Artifact] seat_id={} write failed", seat.seat_id);
      }
    }

    FinishToIdleAndClearCancel();
    guard.committed = true;
    LogInfo("[VisionSession Output] seat_id={} error_code={} routes_cnt={} restart_container={}", seat.seat_id, outcome.error_code, outcome.routes.size(), outcome.restart_container);
    return outcome;
  }

 private:
  auto IsCancelRequested() const noexcept -> bool { return cancel_requested_.load(std::memory_order_acquire); }

  auto SetState(VisionSessionState next) noexcept -> void {
    std::lock_guard<std::mutex> lock(mtx_);
    state_ = next;
  }

  auto FinishToIdleAndClearCancel() noexcept -> void {
    std::lock_guard<std::mutex> lock(mtx_);
    cancel_requested_.store(false, std::memory_order_release);
    if (state_ != VisionSessionState::kFaultRestartPending) {
      state_ = VisionSessionState::kIdle;
    }
  }

  auto HandleCancelled(const SeatSpec& seat,
                       const char* location) -> VisionRequestOutcome {
    FinishToIdleAndClearCancel();
    VisionRequestOutcome outcome{};
    outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kCancelled);
    outcome.cancelled = true;
    outcome.fault_location = location;
    outcome.fault_detail = "goal cancelled cooperatively";
    LogWarning("[VisionSession Output] cancelled seat_id={} location={} error_code={}", seat.seat_id, location, outcome.error_code);
    return outcome;
  }

  auto ReportStage(const SeatSpec& seat,
                   IStageReporter& stage_reporter,
                   VisionStage stage) -> void {
    const auto progress = DescribeVisionStage(stage);
    LogInfo("[VisionSession Progress] seat_id={} step={}/{} stage={} key={} label={} detail={}", seat.seat_id, progress.stage_code, progress.total_stages, progress.stage_code, progress.stage_key,
            progress.stage_label, progress.stage_detail);
    stage_reporter.OnStageStarted(seat.seat_id, progress);
  }

  auto HandleGpuFault(const SeatSpec& seat,
                      IStageReporter& stage_reporter,
                      const char* location,
                      const std::string& detail) -> VisionRequestOutcome {
    SetState(VisionSessionState::kPolishing);
    ReportStage(seat, stage_reporter, VisionStage::kRouteCalc);
    const auto fallback = polisher_->ComputeBlindSpotWaypoints(seat);
    {
      std::lock_guard<std::mutex> lock(mtx_);
      cancel_requested_.store(false, std::memory_order_release);
      state_ = VisionSessionState::kFaultRestartPending;
    }

    VisionRequestOutcome outcome{};
    outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kGpuFaultFallback);
    const auto ser_res = SerializeCellWaypointPlans(seat, cfg_.cell_names, fallback.cell_plans, "blind_spot_waypoints", cfg_.max_route_bytes);
    outcome.routes = ser_res.routes;
    if (ser_res.err != VisionAlarmCode::kOk) {
      LogError("[VisionSession Output] gpu fault fallback serialization warning seat_id={} detail={}", seat.seat_id, ser_res.detail);
    }
    outcome.restart_container = true;
    outcome.fault_location = location;
    outcome.fault_detail = detail;
    LogError("[VisionSession Output] gpu fault fallback seat_id={} location={} error_code={} routes_cnt={} restart_container=true detail={}", seat.seat_id, outcome.fault_location, outcome.error_code,
             outcome.routes.size(), outcome.fault_detail);
    return outcome;
  }

  VisionSessionCfg cfg_;
  std::shared_ptr<sw_zivid_camera::IZividCamera> camera_;
  std::shared_ptr<sw_segmentation::IWrinkleSegmenter> segmenter_;
  std::shared_ptr<IPolishing> polisher_;
  std::shared_ptr<IArtifactWriter> artifact_writer_;

  std::vector<std::uint8_t> rgb_buf_;
  std::vector<float> normal_buf_;
  std::vector<float> snr_buf_;
  std::vector<std::uint8_t> mask_buf_;

  std::atomic<bool> cancel_requested_{false};
  mutable std::mutex mtx_;
  VisionSessionState state_{VisionSessionState::kIdle};
};

VisionSession::VisionSession(VisionSessionCfg cfg,
                             std::shared_ptr<sw_zivid_camera::IZividCamera> camera,
                             std::shared_ptr<sw_segmentation::IWrinkleSegmenter> segmenter,
                             std::shared_ptr<IPolishing> polisher,
                             std::shared_ptr<IArtifactWriter> artifact_writer)
    : impl_(std::make_shared<VisionSessionImpl>(std::move(cfg),
                                                std::move(camera),
                                                std::move(segmenter),
                                                std::move(polisher),
                                                std::move(artifact_writer))) {}

VisionSession::~VisionSession() = default;

auto VisionSession::State() const noexcept -> VisionSessionState { return impl_->State(); }

auto VisionSession::RequestCancel() noexcept -> void { impl_->RequestCancel(); }

auto VisionSession::ClearCancel() noexcept -> void { impl_->ClearCancel(); }

auto VisionSession::ExecuteGoal(const SeatSpec& seat,
                                IStageReporter& stage_reporter) -> VisionRequestOutcome {
  return impl_->ExecuteGoal(seat, stage_reporter);
}

}
