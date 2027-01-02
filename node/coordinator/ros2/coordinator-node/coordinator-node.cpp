#include "coordinator-node/coordinator-node.h"

#include <plaif_logger/logger.h>
#include <plaif_vision_storage/block-storage-factory.h>
#include <plaif_vision_storage/storage-config.h>
#include <spdlog/spdlog.h>

#include <cstdlib>
#include <exception>
#include <memory>
#include <rclcpp_components/register_node_macro.hpp>
#include <string>
#include <utility>

#include "frame-manager/frame-manager-v1.h"
#include "vision-controller/vision-controller-v1.h"

namespace vision::ros2 {

CoordinatorNode::CoordinatorNode(const rclcpp::NodeOptions& options)
    : rclcpp::Node("coordinator_node",
                   options) {
  plaif::logger::Configure("vision");

  client_cb_group_  = create_callback_group(rclcpp::CallbackGroupType::Reentrant);
  storage_cb_group_ = create_callback_group(rclcpp::CallbackGroupType::Reentrant);
  block_storage_    = plaif::storage::BlockStorageFactory::CreateStorage(*this, plaif::storage::StorageConfig{}, storage_cb_group_);
  cam_client_       = std::make_shared<CameraClientRos2>(*this, client_cb_group_);
  seg_client_       = std::make_shared<SegmentationClientRos2>(*this, client_cb_group_);
  pol_client_       = std::make_shared<PolishingClientRos2>(*this, client_cb_group_);

  StartEndpoint(std::make_unique<vision::VisionControllerV1>(std::make_shared<vision::FrameManagerV1>(block_storage_), cam_client_, seg_client_, pol_client_), true);
}

CoordinatorNode::CoordinatorNode(const rclcpp::NodeOptions&         options,
                                 std::unique_ptr<IVisionController> ctrl)
    : rclcpp::Node("coordinator_node",
                   options) {
  plaif::logger::Configure("vision");
  StartEndpoint(std::move(ctrl), false);
}

CoordinatorNode::~CoordinatorNode() {
  stopping_.store(true, std::memory_order_release);
  if (init_thread_.joinable()) {
    init_thread_.join();
  }
  endpoint_.reset();
  pol_client_.reset();
  seg_client_.reset();
  cam_client_.reset();
  block_storage_.reset();
  storage_cb_group_.reset();
  client_cb_group_.reset();
  LogInfo("Vision Container 종료");
  ShutdownPlaifLogger();
}

auto CoordinatorNode::StartEndpoint(std::unique_ptr<IVisionController> ctrl,
                                    bool                               async_start) -> void {
  try {
    endpoint_ = std::make_unique<VisionEndpointRos2>(*this, PLAIF_STEAM_CONFIG_DIR, std::move(ctrl));
  } catch (const std::exception& e) {
    LogError("Vision Container 시작 실패 : {}", e.what());
    endpoint_.reset();
    pol_client_.reset();
    seg_client_.reset();
    cam_client_.reset();
    block_storage_.reset();
    storage_cb_group_.reset();
    client_cb_group_.reset();
    ShutdownPlaifLogger();
    std::_Exit(1);
  }

  if (async_start) {
    init_thread_ = std::thread(&CoordinatorNode::RunStartupInit, this);
    return;
  }
  RunStartupInit();
}

auto CoordinatorNode::RunStartupInit() -> void {
  if (!endpoint_->Start()) {
    if (stopping_.load(std::memory_order_acquire) || !rclcpp::ok(get_node_base_interface()->get_context())) {
      return;
    }
    LogError("Vision Container 시작 실패 : action server 시작 실패");
    ShutdownPlaifLogger();
    std::_Exit(1);
  }

  std::string data_dir = PLAIF_STEAM_DATA_DIR;
  if (const char* env_dir = std::getenv("PLAIF_STEAM_DATA_DIR"); env_dir != nullptr && env_dir[0] != '\0') {
    data_dir = env_dir;
  }
  constexpr const char* kCudaMode = PLAIF_VISION_WITHOUT_CUDA ? "off" : "on";
  LogInfo("Vision Container 시작 : version {}, config {}, data {}, cuda {}", PLAIF_VISION_VERSION, PLAIF_STEAM_CONFIG_DIR, data_dir, kCudaMode);
}

auto CoordinatorNode::ShutdownPlaifLogger() -> void {
  if (const auto logger = spdlog::default_logger(); logger) {
    logger->flush();
  }
  spdlog::shutdown();
}

} // namespace vision::ros2

RCLCPP_COMPONENTS_REGISTER_NODE(vision::ros2::CoordinatorNode)
