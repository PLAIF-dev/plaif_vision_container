#include <plaif_logger/logger.h>

#include <cstdlib>
#include <exception>
#include <memory>
#include <rclcpp/rclcpp.hpp>
#include <string>
#include <utility>

#include "frame-manager/frame-manager-v1.h"
#include "vision-controller/vision-controller-v1.h"
#include "vision-endpoint/vision-endpoint-ros2.h"

int main(int    argc,
         char** argv) {
  rclcpp::init(argc, argv);
  plaif::logger::Configure("vision");

  std::shared_ptr<rclcpp::Node>                     cam_node;
  std::shared_ptr<rclcpp::Node>                     seg_node;
  std::shared_ptr<rclcpp::Node>                     polish_node;
  std::shared_ptr<rclcpp::Node>                     coord_node;
  std::unique_ptr<vision::ros2::VisionEndpointRos2> endpoint;

  try {
    rclcpp::NodeOptions opts;
    opts.use_intra_process_comms(true);

    cam_node    = std::make_shared<rclcpp::Node>("camera_node", opts);
    seg_node    = std::make_shared<rclcpp::Node>("segmentation_node", opts);
    polish_node = std::make_shared<rclcpp::Node>("polishing_node", opts);
    coord_node  = std::make_shared<rclcpp::Node>("coordinator_node", opts);

    auto frame_mgr = std::make_shared<vision::FrameManagerV1>();
    auto ctrl      = std::make_unique<vision::VisionControllerV1>(
        std::move(frame_mgr),
        nullptr,
        nullptr,
        nullptr);
    endpoint = std::make_unique<vision::ros2::VisionEndpointRos2>(
        *coord_node,
        PLAIF_STEAM_CONFIG_DIR,
        std::move(ctrl));
  } catch (const std::exception& e) {
    LogError("Vision Container 시작 실패 : {}", e.what());
    endpoint.reset();
    coord_node.reset();
    polish_node.reset();
    seg_node.reset();
    cam_node.reset();
    rclcpp::shutdown();
    return 1;
  }

  if (!endpoint->Start()) {
    LogError("Vision Container 시작 실패 : action server 시작 실패");
    endpoint.reset();
    coord_node.reset();
    polish_node.reset();
    seg_node.reset();
    cam_node.reset();
    rclcpp::shutdown();
    return 1;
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

  rclcpp::executors::MultiThreadedExecutor exec;
  exec.add_node(cam_node);
  exec.add_node(seg_node);
  exec.add_node(polish_node);
  exec.add_node(coord_node);
  exec.spin();

  LogInfo("Vision Container 종료");
  endpoint.reset();
  coord_node.reset();
  polish_node.reset();
  seg_node.reset();
  cam_node.reset();
  rclcpp::shutdown();
  return 0;
}
