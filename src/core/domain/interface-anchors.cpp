#include <plaif_vision_container/interface/i-artifact-writer.h>
#include <plaif_vision_container/interface/i-polishing.h>
#include <plaif_vision_container/interface/i-stage-reporter.h>

namespace plaif_vision_container {

namespace {

inline constexpr double kMmToM = 0.001;
inline constexpr double kDegToRad = 3.14159265358979323846 / 180.0;

}

IPolishing::~IPolishing() = default;

IArtifactWriter::~IArtifactWriter() = default;

IStageReporter::~IStageReporter() = default;

auto ToStudioPose(const WaypointPose& pose_mm_deg) noexcept -> StudioPose {
  return StudioPose{
      pose_mm_deg.x_mm * kMmToM, pose_mm_deg.y_mm * kMmToM, pose_mm_deg.z_mm * kMmToM, pose_mm_deg.rx_deg * kDegToRad, pose_mm_deg.ry_deg * kDegToRad, pose_mm_deg.rz_deg * kDegToRad,
  };
}

auto DescribeVisionStage(VisionStage stage) noexcept -> VisionStageProgress {
  switch (stage) {
    case VisionStage::kCapture:
      return VisionStageProgress{
          VisionStage::kCapture, kStageCapture, kTotalVisionStages, "capture", "촬영", "zivid_2d3d_capture",
      };
    case VisionStage::kWrinkleDetect:
      return VisionStageProgress{
          VisionStage::kWrinkleDetect, kStageWrinkleDetect, kTotalVisionStages, "segmentation", "주름 검출", "wrinkle_mask_segmentation",
      };
    case VisionStage::kRouteCalc:
      return VisionStageProgress{
          VisionStage::kRouteCalc, kStageRouteCalc, kTotalVisionStages, "polishing", "경로 계산", "polishing_waypoint_route_calc",
      };
    default:
      return VisionStageProgress{
          stage, static_cast<std::uint8_t>(stage), kTotalVisionStages, "unknown", "미정", "unknown_stage",
      };
  }
}

}
