#pragma once

#include <plaif_vision_storage/interface/block-storage.h>

#include <atomic>
#include <memory>
#include <rclcpp/rclcpp.hpp>
#include <thread>

#include "client/camera-client-ros2.h"
#include "client/polishing-client-ros2.h"
#include "client/segmentation-client-ros2.h"
#include "vision-controller.h"
#include "vision-endpoint/vision-endpoint-ros2.h"

namespace vision::ros2 {

class CoordinatorNode final : public rclcpp::Node {
 public:
  explicit CoordinatorNode(const rclcpp::NodeOptions& options);
  CoordinatorNode(const rclcpp::NodeOptions&         options,
                  std::unique_ptr<IVisionController> ctrl);
  ~CoordinatorNode() override;

  CoordinatorNode(const CoordinatorNode&)                    = delete;
  auto operator=(const CoordinatorNode&) -> CoordinatorNode& = delete;
  CoordinatorNode(CoordinatorNode&&)                         = delete;
  auto operator=(CoordinatorNode&&) -> CoordinatorNode&      = delete;

 private:
  auto StartEndpoint(std::unique_ptr<IVisionController> ctrl,
                     bool                               async_start) -> void;
  auto RunStartupInit() -> void;
  auto ShutdownPlaifLogger() -> void;

  rclcpp::CallbackGroup::SharedPtr               client_cb_group_;
  rclcpp::CallbackGroup::SharedPtr               storage_cb_group_;
  std::shared_ptr<plaif::storage::IBlockStorage> block_storage_;
  std::shared_ptr<CameraClientRos2>              cam_client_;
  std::shared_ptr<SegmentationClientRos2>        seg_client_;
  std::shared_ptr<PolishingClientRos2>           pol_client_;
  std::unique_ptr<VisionEndpointRos2>            endpoint_;

  std::atomic<bool> stopping_{false};
  std::thread       init_thread_;
};

} // namespace vision::ros2
