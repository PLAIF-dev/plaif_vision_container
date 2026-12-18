#pragma once

#include <plaif_vision_container/vision-container-export.h>

#include <cstdint>
#include <string>

namespace plaif_vision_container {

inline constexpr std::uint8_t kStageCapture = 1U;
inline constexpr std::uint8_t kStageWrinkleDetect = 2U;
inline constexpr std::uint8_t kStageRouteCalc = 3U;
inline constexpr std::uint8_t kTotalVisionStages = 3U;

enum class VisionStage : std::uint8_t {
  kCapture = kStageCapture,
  kWrinkleDetect = kStageWrinkleDetect,
  kRouteCalc = kStageRouteCalc,
};

struct VisionStageProgress final {
  VisionStage stage{VisionStage::kCapture};
  std::uint8_t stage_code{kStageCapture};
  std::uint8_t total_stages{kTotalVisionStages};
  const char* stage_key{"capture"};
  const char* stage_label{"촬영"};
  const char* stage_detail{"zivid_2d3d_capture"};
};

VISION_CONTAINER_EXPORT auto DescribeVisionStage(VisionStage stage) noexcept -> VisionStageProgress;

class VISION_CONTAINER_EXPORT IStageReporter {
 public:
  virtual ~IStageReporter();

  virtual auto OnStageStarted(const std::string& seat_id,
                              const VisionStageProgress& progress) -> void = 0;
};

}
