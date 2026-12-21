#include <plaif_vision_container/vision-session.h>

namespace plaif_vision_container {

auto DescribeVisionAlarm(VisionAlarmCode code) noexcept -> VisionAlarmInfo {
  switch (code) {
    case VisionAlarmCode::kOk:
      return VisionAlarmInfo{0U, "ok", "정상"};
    case VisionAlarmCode::kBusyRejected:
      return VisionAlarmInfo{2611U, "vision_busy_rejected", "VISION 처리 중 요청 거절"};
    case VisionAlarmCode::kCaptureFailed:
      return VisionAlarmInfo{2612U, "vision_capture_failed", "VISION 촬영 실패"};
    case VisionAlarmCode::kSegmentationFailed:
      return VisionAlarmInfo{2613U, "vision_segmentation_failed", "VISION 주름 검출 실패"};
    case VisionAlarmCode::kGpuFaultFallback:
      return VisionAlarmInfo{2614U, "vision_gpu_fault_fallback", "VISION GPU 오류 폴백"};
    case VisionAlarmCode::kPolishingFailed:
      return VisionAlarmInfo{2615U, "vision_polishing_failed", "VISION 경로 계산 실패"};
    case VisionAlarmCode::kArtifactWriteFailed:
      return VisionAlarmInfo{2616U, "vision_artifact_write_failed", "VISION 이미지 저장 실패"};
    case VisionAlarmCode::kCancelled:
      return VisionAlarmInfo{2617U, "vision_cancelled", "VISION 작업 취소"};
    case VisionAlarmCode::kRouteValidationFailed:
      return VisionAlarmInfo{2618U, "vision_route_validation_failed", "VISION 경로 JSON 검증 실패"};
    case VisionAlarmCode::kRouteSizeExceeded:
      return VisionAlarmInfo{2619U, "vision_route_size_exceeded", "VISION 경로 JSON 용량 초과"};
    case VisionAlarmCode::kInvalidSeatSpec:
      return VisionAlarmInfo{2620U, "vision_invalid_seat_spec", "VISION 시트 정보 오류"};
    default:
      return VisionAlarmInfo{2699U, "vision_unknown_error", "VISION UNKNOWN 에러"};
  }
}

}
