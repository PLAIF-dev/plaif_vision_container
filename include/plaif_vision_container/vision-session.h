#pragma once

#include <plaif_vision_container/interface/i-artifact-writer.h>
#include <plaif_vision_container/interface/i-polishing.h>
#include <plaif_vision_container/interface/i-stage-reporter.h>
#include <plaif_vision_container/vision-container-export.h>
#include <sw_segmentation/interface/i-wrinkle-segmenter.h>
#include <sw_zivid_camera/interface/i-zivid-camera.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace plaif_vision_container {

enum class VisionSessionState : std::uint8_t {
  kIdle = 0,
  kCapturing = 1,
  kSegmenting = 2,
  kPolishing = 3,
  kFaultRestartPending = 4,
};

enum class VisionAlarmCode : std::uint8_t {
  kOk = 0,
  kBusyRejected = 1,
  kCaptureFailed = 2,
  kSegmentationFailed = 3,
  kGpuFaultFallback = 4,
  kPolishingFailed = 5,
  kArtifactWriteFailed = 6,
  kCancelled = 7,
  kRouteValidationFailed = 8,
  kRouteSizeExceeded = 9,
  kInvalidSeatSpec = 10,
};

struct VisionAlarmInfo final {
  std::uint16_t alarm_code{0};
  const char* key{"ok"};
  const char* name{"정상"};
};

VISION_CONTAINER_EXPORT auto DescribeVisionAlarm(VisionAlarmCode code) noexcept -> VisionAlarmInfo;

inline constexpr std::size_t kDefaultMaxRouteBytes = 4U * 1024U * 1024U;
inline constexpr std::int64_t kDefaultCancelDeadlineMs = 5000;

struct VisionSessionCfg final {
  int frame_width{2448};
  int frame_height{2048};
  std::string settings_yml_path;
  sw_segmentation::SegParams seg_params{};
  std::vector<std::string> cell_names{};
  std::size_t max_route_bytes{kDefaultMaxRouteBytes};
  std::int64_t cancel_deadline_ms{kDefaultCancelDeadlineMs};
};

struct VisionRequestOutcome final {
  std::uint8_t error_code{0};
  std::vector<CellRoutePlan> routes;
  bool rejected_busy{false};
  bool cancelled{false};
  bool restart_container{false};
  std::string fault_location;
  std::string fault_detail;
};

class VisionSessionImpl;

class VISION_CONTAINER_EXPORT VisionSession final {
 public:
  VisionSession(VisionSessionCfg cfg,
                std::shared_ptr<sw_zivid_camera::IZividCamera> camera,
                std::shared_ptr<sw_segmentation::IWrinkleSegmenter> segmenter,
                std::shared_ptr<IPolishing> polisher,
                std::shared_ptr<IArtifactWriter> artifact_writer);
  ~VisionSession();

  VisionSession(const VisionSession&) = delete;
  auto operator=(const VisionSession&) -> VisionSession& = delete;
  VisionSession(VisionSession&&) = delete;
  auto operator=(VisionSession&&) -> VisionSession& = delete;

  auto State() const noexcept -> VisionSessionState;
  auto RequestCancel() noexcept -> void;
  auto ClearCancel() noexcept -> void;
  auto ExecuteGoal(const SeatSpec& seat,
                   IStageReporter& stage_reporter) -> VisionRequestOutcome;

 private:
  std::shared_ptr<VisionSessionImpl> impl_;
};

}
