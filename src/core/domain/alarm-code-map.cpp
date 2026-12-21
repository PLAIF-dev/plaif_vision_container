#include <plaif_vision_container/alarm-code-map.h>

namespace plaif_vision_container {

auto MapVisionAlarmCode(VisionAlarmCode code) noexcept -> VisionAlarmMeta {
  switch (code) {
    case VisionAlarmCode::kOk:
      return VisionAlarmMeta{VisionAlarmCode::kOk, 0U, 0U, "ok", 0U, "ok"};
    case VisionAlarmCode::kBusyRejected:
      return VisionAlarmMeta{VisionAlarmCode::kBusyRejected, 1U, 2602U, "vision_rejected", 2602U, "vision_rejected"};
    case VisionAlarmCode::kCaptureFailed:
      return VisionAlarmMeta{VisionAlarmCode::kCaptureFailed, 2U, 2604U, "vision_error", 2611U, "vision_capture_failed"};
    case VisionAlarmCode::kSegmentationFailed:
      return VisionAlarmMeta{VisionAlarmCode::kSegmentationFailed, 3U, 2604U, "vision_error", 2612U, "vision_segmentation_failed"};
    case VisionAlarmCode::kGpuFaultFallback:
      return VisionAlarmMeta{VisionAlarmCode::kGpuFaultFallback, 4U, 2604U, "vision_error", 2613U, "vision_gpu_fault_fallback"};
    case VisionAlarmCode::kPolishingFailed:
      return VisionAlarmMeta{VisionAlarmCode::kPolishingFailed, 5U, 2604U, "vision_error", 2614U, "vision_polishing_failed"};
    case VisionAlarmCode::kArtifactWriteFailed:
      return VisionAlarmMeta{VisionAlarmCode::kArtifactWriteFailed, 6U, 2604U, "vision_error", 2615U, "vision_artifact_write_failed"};
    case VisionAlarmCode::kCanceled:
      return VisionAlarmMeta{VisionAlarmCode::kCanceled, 7U, 2603U, "vision_timeout", 2603U, "vision_timeout"};
    default:
      return VisionAlarmMeta{code, static_cast<std::uint8_t>(code), 2604U, "vision_error", 2604U, "vision_error"};
  }
}

auto MapVisionWireErrorCode(std::uint8_t wire_code) noexcept -> VisionAlarmMeta { return MapVisionAlarmCode(static_cast<VisionAlarmCode>(wire_code)); }

}
