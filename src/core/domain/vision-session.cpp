#include <plaif_logger/logger.h>
#include <plaif_vision_container/route-schema.h>
#include <plaif_vision_container/vision-session.h>

#include <cstddef>
#include <exception>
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

  auto Cancel() noexcept -> void {
    std::lock_guard<std::mutex> lock(mtx_);
    cancel_requested_ = true;
  }

  auto ClearCancel() noexcept -> void {
    std::lock_guard<std::mutex> lock(mtx_);
    cancel_requested_ = false;
  }

  auto ExecuteGoal(const SeatSpec& seat,
                   IStageReporter& stage_reporter) -> VisionRequestOutcome {
    VisionRequestOutcome outcome{};
    {
      std::lock_guard<std::mutex> lock(mtx_);
      if (state_ == VisionSessionState::kFaultRestartPending) {
        cancel_requested_ = false;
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
        cancel_requested_ = false;
        outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kPolishingFailed);
        outcome.routes = BuildEmptyCellRoutes(seat, cfg_.cell_names, "invalid_seat");
        outcome.fault_location = "session";
        outcome.fault_detail = "seat_id is empty";
        LogError("[VisionSession Input] invalid empty seat_id -> error_code={}", outcome.error_code);
        return outcome;
      }
      state_ = VisionSessionState::kCapturing;
    }

    struct StateResetGuard final {
      VisionSessionImpl* self{nullptr};
      bool active{true};
      ~StateResetGuard() {
        if (active && self != nullptr) {
          self->ResetUnlessFaultLatched();
        }
      }
    } guard{this, true};

    try {
      LogInfo("[VisionSession Input] seat_id={} model={} drive_type={} side={} material={} frame={}x{}", seat.seat_id, seat.model, seat.drive_type, seat.side, seat.material, cfg_.frame_width,
              cfg_.frame_height);

      if (IsCancelRequested()) {
        guard.active = false;
        return FinishCanceled(seat, {}, "canceled before capture");
      }

      if (camera_ == nullptr || segmenter_ == nullptr || polisher_ == nullptr) {
        guard.active = false;
        FinishIdleAndClearCancel();
        outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kPolishingFailed);
        outcome.routes = BuildEmptyCellRoutes(seat, cfg_.cell_names, "missing_dependency");
        outcome.fault_location = "session";
        outcome.fault_detail = "missing vision session dependency";
        LogError("[VisionSession Output] seat_id={} error_code={} detail={}", seat.seat_id, outcome.error_code, outcome.fault_detail);
        return outcome;
      }

      ReportStage(seat, stage_reporter, VisionStage::kCapture);
      sw_zivid_camera::ZividFrameBuf frame_buf{rgb_buf_.data(), rgb_buf_.size(), normal_buf_.data(), normal_buf_.size(), snr_buf_.data(), snr_buf_.size()};
      const auto cap_res = camera_->Capture(sw_zivid_camera::ZividCaptureReq{cfg_.settings_yml_path}, frame_buf);
      if (cap_res.err != sw_zivid_camera::ZividCamErr::kOk) {
        if (IsCameraGpuFault(cap_res.err)) {
          guard.active = false;
          return HandleGpuFault(seat, stage_reporter, "capture", cap_res.detail);
        }
        guard.active = false;
        FinishIdleAndClearCancel();
        outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kCaptureFailed);
        outcome.routes = BuildEmptyCellRoutes(seat, cfg_.cell_names, "capture_failed");
        outcome.fault_location = "capture";
        outcome.fault_detail = cap_res.detail;
        LogError("[VisionSession Output] seat_id={} error_code={} location=capture detail={}", seat.seat_id, outcome.error_code, outcome.fault_detail);
        return outcome;
      }

      if (IsCancelRequested()) {
        guard.active = false;
        return FinishCanceled(seat, {}, "canceled after capture");
      }

      SetState(VisionSessionState::kSegmenting);
      ReportStage(seat, stage_reporter, VisionStage::kWrinkleDetect);
      const sw_segmentation::NormalSnrView norm_snr{normal_buf_.data(), normal_buf_.size(), snr_buf_.data(), snr_buf_.size(), cfg_.frame_width, cfg_.frame_height};
      sw_segmentation::MaskBuf mask_out{mask_buf_.data(), mask_buf_.size(), cfg_.frame_width, cfg_.frame_height};
      const auto seg_st = segmenter_->Segment(norm_snr, cfg_.seg_params, mask_out);
      if (seg_st.err != sw_segmentation::SegErr::kOk) {
        if (IsSegGpuFault(seg_st.err)) {
          guard.active = false;
          return HandleGpuFault(seat, stage_reporter, "segmentation", seg_st.detail);
        }
        guard.active = false;
        FinishIdleAndClearCancel();
        outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kSegmentationFailed);
        outcome.routes = BuildEmptyCellRoutes(seat, cfg_.cell_names, "segmentation_failed");
        outcome.fault_location = "segmentation";
        outcome.fault_detail = seg_st.detail;
        LogError("[VisionSession Output] seat_id={} error_code={} location=segmentation detail={}", seat.seat_id, outcome.error_code, outcome.fault_detail);
        return outcome;
      }

      if (IsCancelRequested()) {
        guard.active = false;
        return FinishCanceled(seat, {}, "canceled after segmentation");
      }

      SetState(VisionSessionState::kPolishing);
      ReportStage(seat, stage_reporter, VisionStage::kRouteCalc);
      const PolishingReq polish_req{seat, WrinkleMaskView{mask_buf_.data(), cfg_.frame_width, cfg_.frame_height, cfg_.frame_width}};
      const auto polish_res = polisher_->ComputeWaypoints(polish_req);
      if (polish_res.err != PolishingErr::kOk) {
        guard.active = false;
        FinishIdleAndClearCancel();
        outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kPolishingFailed);
        outcome.routes = BuildEmptyCellRoutes(seat, cfg_.cell_names, "polishing_failed");
        outcome.fault_location = "polishing";
        outcome.fault_detail = polish_res.detail;
        LogError("[VisionSession Output] seat_id={} error_code={} location=polishing detail={}", seat.seat_id, outcome.error_code, outcome.fault_detail);
        return outcome;
      }

      const char* mode_tag = polish_res.detail == "blind_spot_fallback" ? "blind_spot_waypoints" : "wrinkle_waypoints";
      outcome.routes = SerializeCellWaypointPlans(seat, polish_res.cell_plans, cfg_.cell_names, mode_tag);
      const auto validation_err = SanitizeRoutes(seat, outcome.routes);
      if (!validation_err.empty()) {
        guard.active = false;
        FinishIdleAndClearCancel();
        outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kPolishingFailed);
        outcome.fault_location = "route_validation";
        outcome.fault_detail = validation_err;
        LogError("[VisionSession Output] seat_id={} route validation failed detail={}", seat.seat_id, outcome.fault_detail);
        return outcome;
      }

      if (IsCancelRequested()) {
        guard.active = false;
        return FinishCanceled(seat, std::move(outcome.routes), "canceled after polishing");
      }

      if (artifact_writer_ != nullptr) {
        const ArtifactBundleView bundle{
            seat.seat_id, rgb_buf_.data(), rgb_buf_.size(), mask_buf_.data(), mask_buf_.size(), cfg_.frame_width, cfg_.frame_height, &polish_res.overlay_marks,
        };
        if (!artifact_writer_->WriteSeatArtifacts(bundle)) {
          outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kArtifactWriteFailed);
          outcome.fault_location = "artifact";
          outcome.fault_detail = "failed writing seat artifacts";
          LogError("[VisionSession Artifact] seat_id={} write failed", seat.seat_id);
        }
      }

      guard.active = false;
      FinishIdleAndClearCancel();
      LogInfo("[VisionSession Output] seat_id={} error_code={} routes_cnt={} restart_container={}", seat.seat_id, outcome.error_code, outcome.routes.size(), outcome.restart_container);
      return outcome;
    } catch (const std::exception& err) {
      guard.active = false;
      ResetUnlessFaultLatched();
      outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kPolishingFailed);
      outcome.routes = BuildEmptyCellRoutes(seat, cfg_.cell_names, "exception");
      outcome.fault_location = "session_exception";
      outcome.fault_detail = err.what();
      LogError("[VisionSession Output] seat_id={} exception detail={}", seat.seat_id, outcome.fault_detail);
      return outcome;
    }
  }

 private:
  auto SanitizeRoutes(const SeatSpec& seat,
                      std::vector<CellRoutePlan>& routes) -> std::string {
    std::string first_err;
    for (auto& route : routes) {
      const auto validation = ValidateWrinkleRouteJson(route.route_json);
      if (!validation.valid) {
        if (first_err.empty()) {
          first_err = route.cell + ": " + validation.err_detail;
        }
        const auto replacement = BuildEmptyCellRoutes(seat, {route.cell}, "invalid_replaced");
        if (!replacement.empty()) {
          route.route_json = replacement[0].route_json;
        }
      }
    }
    return first_err;
  }

  auto IsCancelRequested() const noexcept -> bool {
    std::lock_guard<std::mutex> lock(mtx_);
    return cancel_requested_;
  }

  auto SetState(VisionSessionState next) noexcept -> void {
    std::lock_guard<std::mutex> lock(mtx_);
    state_ = next;
  }

  auto FinishIdleAndClearCancel() noexcept -> void {
    std::lock_guard<std::mutex> lock(mtx_);
    state_ = VisionSessionState::kIdle;
    cancel_requested_ = false;
  }

  auto ResetUnlessFaultLatched() noexcept -> void {
    std::lock_guard<std::mutex> lock(mtx_);
    if (state_ != VisionSessionState::kFaultRestartPending) {
      state_ = VisionSessionState::kIdle;
    }
    cancel_requested_ = false;
  }

  auto FinishCanceled(const SeatSpec& seat,
                      std::vector<CellRoutePlan> partial_routes,
                      const char* reason) -> VisionRequestOutcome {
    FinishIdleAndClearCancel();
    VisionRequestOutcome outcome{};
    outcome.canceled = true;
    outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kCanceled);
    outcome.routes = partial_routes.empty() ? BuildEmptyCellRoutes(seat, cfg_.cell_names, "canceled") : std::move(partial_routes);
    outcome.fault_location = "cancel";
    outcome.fault_detail = reason;
    LogWarning("[VisionSession Output] canceled seat_id={} error_code={} routes_cnt={} detail={}", seat.seat_id, outcome.error_code, outcome.routes.size(), outcome.fault_detail);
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
      state_ = VisionSessionState::kFaultRestartPending;
      cancel_requested_ = false;
    }

    VisionRequestOutcome outcome{};
    outcome.error_code = static_cast<std::uint8_t>(VisionAlarmCode::kGpuFaultFallback);
    outcome.routes = SerializeCellWaypointPlans(seat, fallback.cell_plans, cfg_.cell_names, "blind_spot_waypoints");
    const auto sanitize_err = SanitizeRoutes(seat, outcome.routes);
    if (!sanitize_err.empty()) {
      LogError("[VisionSession Output] gpu fault fallback sanitized invalid route seat_id={} detail={}", seat.seat_id, sanitize_err);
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

  mutable std::mutex mtx_;
  VisionSessionState state_{VisionSessionState::kIdle};
  bool cancel_requested_{false};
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

auto VisionSession::Cancel() noexcept -> void { impl_->Cancel(); }

auto VisionSession::ClearCancel() noexcept -> void { impl_->ClearCancel(); }

auto VisionSession::ExecuteGoal(const SeatSpec& seat,
                                IStageReporter& stage_reporter) -> VisionRequestOutcome {
  return impl_->ExecuteGoal(seat, stage_reporter);
}

}
