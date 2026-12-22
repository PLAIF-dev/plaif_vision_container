#pragma once

#include <cstdint>
#include <memory>
#include <mutex>

#include "coordinator/interface/camera-client.h"
#include "coordinator/interface/polishing-client.h"
#include "coordinator/interface/segmentation-client.h"
#include "coordinator/interface/vision-controller.h"

namespace vision {

enum class ControllerState : std::uint8_t {
  kIdle = 0,
  kRunning = 1,
  kCanceling = 2,
};

class VisionControllerV1 final : public IVisionController {
 public:
  VisionControllerV1(std::shared_ptr<ICameraClient> camera_client,
                     std::shared_ptr<ISegmentationClient> segmentation_client,
                     std::shared_ptr<IPolishingClient> polishing_client);
  ~VisionControllerV1() override;

  VisionControllerV1(const VisionControllerV1&) = delete;
  auto operator=(const VisionControllerV1&) -> VisionControllerV1& = delete;
  VisionControllerV1(VisionControllerV1&&) = delete;
  auto operator=(VisionControllerV1&&) -> VisionControllerV1& = delete;

  auto CanAcceptGoal(const SeatInfo& seat) const -> bool override;
  auto ExecuteGoal(const SeatInfo& seat,
                   StageCallback on_stage) -> RouteResult override;
  auto CancelGoal() -> void override;

 private:
  auto IsCancelRequested() const -> bool;

  std::shared_ptr<ICameraClient> camera_client_;
  std::shared_ptr<ISegmentationClient> segmentation_client_;
  std::shared_ptr<IPolishingClient> polishing_client_;

  mutable std::mutex state_mtx_;
  ControllerState state_{ControllerState::kIdle};
};

}
