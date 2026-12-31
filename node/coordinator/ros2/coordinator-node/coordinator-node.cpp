#include "coordinator-node/coordinator-node.h"

#include <plaif_logger/logger.h>
#include <spdlog/spdlog.h>

#include <cstdlib>
#include <exception>
#include <memory>
#include <rclcpp_components/register_node_macro.hpp>
#include <stdexcept>
#include <string>
#include <utility>

#include "frame-manager/frame-manager-v1.h"
#include "vision-controller/vision-controller-v1.h"

namespace vision::ros2 {
namespace {

auto ShutdownPlaifLogger() -> void {
  if (const auto logger = spdlog::default_logger(); logger) {
    logger->flush();
  }
  spdlog::shutdown();
}

} // namespace

CoordinatorNode::CoordinatorNode(const rclcpp::NodeOptions& options)
    : rclcpp::Node("coordinator_node", options) {
  plaif::logger::Configure("vision");

  try {
    auto frame_mgr = std::make_shared<vision::FrameManagerV1>();
    auto ctrl      = std::make_unique<vision::VisionControllerV1>(
        std::move(frame_mgr),
        nullptr,
        nullptr,
        nullptr);
    endpoint_ = std::make_unique<VisionEndpointRos2>(
        *this,
        PLAIF_STEAM_CONFIG_DIR,
        std::move(ctrl));
  } catch (const std::exception& e) {
    LogError("Vision Container 시작 실패 : {}", e.what());
    endpoint_.reset();
    ShutdownPlaifLogger();
    throw;
  }

  if (!endpoint_->Start()) {
    LogError("Vision Container 시작 실패 : action server 시작 실패");
    endpoint_.reset();
    ShutdownPlaifLogger();
    throw std::runtime_error("VisionEndpointRos2 start failed");
  }

  std::string data_dir = PLAIF_STEAM_DATA_DIR;
  if (const char* env_dir = std::getenv("PLAIF_STEAM_DATA_DIR");
      env_dir != nullptr && env_dir[0] != '\0') {
    data_dir = env_dir;
  }
  constexpr const char* kCudaMode = PLAIF_VISION_WITHOUT_CUDA ? "off" : "on";
  LogInfo("Vision Container 시작 : version {}, config {}, data {}, cuda {}",
          PLAIF_VISION_VERSION,
          PLAIF_STEAM_CONFIG_DIR,
          data_dir,
          kCudaMode);
}

CoordinatorNode::~CoordinatorNode() {
  endpoint_.reset();
  LogInfo("Vision Container 종료");
  ShutdownPlaifLogger();
}

} // namespace vision::ros2

RCLCPP_COMPONENTS_REGISTER_NODE(vision::ros2::CoordinatorNode)
