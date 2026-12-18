#include <plaif_logger/logger.h>
#include <plaif_vision_container/request-route-server.h>
#include <rclcpp/rclcpp.hpp>

#include <memory>
#include <string>

#ifndef PLAIF_STEAM_CONFIG_DIR
#define PLAIF_STEAM_CONFIG_DIR "/etc/plaif/pj_hyundai_steam"
#endif

auto main(int argc,
          char** argv) -> int {
  rclcpp::init(argc, argv);
  auto logger = plaif::logger::Configure("plaif_vision_container");
  const std::string config_dir(PLAIF_STEAM_CONFIG_DIR);

  plaif_vision_container::SteamVisionConfig cfg{};
  cfg.config_dir = config_dir;
  cfg.use_logging_stubs = true;
  cfg.camera.default_settings_yml = config_dir + "/camera/2_plus_lr110.yml";
  cfg.session.settings_yml_path = cfg.camera.default_settings_yml;

  LogInfo("plaif_vision_container starting config_dir={} action={}", config_dir, plaif_vision_container::kRequestRouteActionName);
  auto node = std::make_shared<plaif_vision_container::RequestRouteServer>(cfg);
  rclcpp::spin(node);
  node.reset();
  LogInfo("plaif_vision_container stopped");
  logger->flush();
  rclcpp::shutdown();
  return 0;
}
