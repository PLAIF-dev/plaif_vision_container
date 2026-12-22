#include <plaif_logger/logger.h>

#include <exception>
#include <memory>
#include <rclcpp/rclcpp.hpp>

int main(int    argc,
         char** argv) {
  rclcpp::init(argc, argv);
  plaif::logger::Configure("vision");

  std::shared_ptr<rclcpp::Node> cam_node;
  std::shared_ptr<rclcpp::Node> seg_node;
  std::shared_ptr<rclcpp::Node> polish_node;
  std::shared_ptr<rclcpp::Node> coord_node;

  try {
    rclcpp::NodeOptions opts;
    opts.use_intra_process_comms(true);

    cam_node = std::make_shared<rclcpp::Node>("camera_node", opts);
    seg_node = std::make_shared<rclcpp::Node>("segmentation_node", opts);
    polish_node = std::make_shared<rclcpp::Node>("polishing_node", opts);
    coord_node = std::make_shared<rclcpp::Node>("coordinator_node", opts);
  } catch (const std::exception& e) {
    LogError("Vision Container 시작 실패 : {}", e.what());
    rclcpp::shutdown();
    return 1;
  }

  LogInfo("Vision Container 시작 : version {}, config {}", PLAIF_VISION_VERSION, PLAIF_STEAM_CONFIG_DIR);

  rclcpp::executors::MultiThreadedExecutor exec;
  exec.add_node(cam_node);
  exec.add_node(seg_node);
  exec.add_node(polish_node);
  exec.add_node(coord_node);
  exec.spin();

  LogInfo("Vision Container 종료");
  coord_node.reset();
  polish_node.reset();
  seg_node.reset();
  cam_node.reset();
  rclcpp::shutdown();
  return 0;
}
