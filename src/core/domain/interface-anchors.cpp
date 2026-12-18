#include <plaif_vision_container/interface/i-artifact-writer.h>
#include <plaif_vision_container/interface/i-polishing.h>
#include <plaif_vision_container/interface/i-stage-reporter.h>

namespace plaif_vision_container {

IPolishing::~IPolishing() = default;

IArtifactWriter::~IArtifactWriter() = default;

IStageReporter::~IStageReporter() = default;

auto DescribeVisionStage(VisionStage stage) noexcept -> VisionStageProgress {
  switch (stage) {
    case VisionStage::kCapture:
      return VisionStageProgress{
          VisionStage::kCapture,
          kStageCapture,
          kTotalVisionStages,
          "capture",
          "촬영",
          "zivid_2d3d_capture",
      };
    case VisionStage::kWrinkleDetect:
      return VisionStageProgress{
          VisionStage::kWrinkleDetect,
          kStageWrinkleDetect,
          kTotalVisionStages,
          "segmentation",
          "주름 검출",
          "wrinkle_mask_segmentation",
      };
    case VisionStage::kRouteCalc:
      return VisionStageProgress{
          VisionStage::kRouteCalc,
          kStageRouteCalc,
          kTotalVisionStages,
          "polishing",
          "경로 계산",
          "polishing_waypoint_route_calc",
      };
    default:
      return VisionStageProgress{
          stage,
          static_cast<std::uint8_t>(stage),
          kTotalVisionStages,
          "unknown",
          "미정",
          "unknown_stage",
      };
  }
}

}
