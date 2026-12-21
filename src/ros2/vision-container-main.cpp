#include <plaif_logger/logger.h>
#include <plaif_vision_container/request-route-server.h>

#include <cstdint>
#include <memory>
#include <rclcpp/rclcpp.hpp>
#include <string>

#ifndef PLAIF_STEAM_CONFIG_DIR
#define PLAIF_STEAM_CONFIG_DIR "/etc/plaif/pj_hyundai_steam"
#endif

namespace {

auto LoadConfigFromParameters(const std::string& default_config_dir) -> plaif_vision_container::SteamVisionConfig {
  auto param_node = std::make_shared<rclcpp::Node>("plaif_vision_container");
  plaif_vision_container::SteamVisionConfig cfg{};

  const std::string param_config_dir = param_node->declare_parameter<std::string>("config_dir", "");
  cfg.config_dir = param_config_dir.empty() ? default_config_dir : param_config_dir;
  cfg.use_logging_stubs = param_node->declare_parameter<bool>("use_logging_stubs", true);
  cfg.session.frame_width = static_cast<int>(param_node->declare_parameter<std::int64_t>("frame_width", 2448));
  cfg.session.frame_height = static_cast<int>(param_node->declare_parameter<std::int64_t>("frame_height", 2048));
  const std::string settings_path = param_node->declare_parameter<std::string>("settings_yml_path", "");
  cfg.camera.default_settings_yml = settings_path.empty() ? (cfg.config_dir + "/camera/2_plus_lr110.yml") : settings_path;
  cfg.session.settings_yml_path = cfg.camera.default_settings_yml;
  cfg.session.seg_params.threshold = static_cast<float>(param_node->declare_parameter<double>("seg_threshold", 0.5));
  cfg.artifact_dir = param_node->declare_parameter<std::string>("artifact_dir", "");
  cfg.model_runtime_root = param_node->declare_parameter<std::string>("model_runtime_root", "");
  cfg.model_family = param_node->declare_parameter<std::string>("model_family", "");
  cfg.model_task = param_node->declare_parameter<std::string>("model_task", "");
  cfg.model_bundle = param_node->declare_parameter<std::string>("model_bundle", "");
  cfg.goal_accept_settle_ms = param_node->declare_parameter<std::int64_t>("goal_accept_settle_ms", 10);
  cfg.feedback_settle_ms = param_node->declare_parameter<std::int64_t>("feedback_settle_ms", 10);
  cfg.cancel_deadline_ms = param_node->declare_parameter<std::int64_t>("cancel_deadline_ms", 1000);
  cfg.shutdown_on_gpu_fault = param_node->declare_parameter<bool>("shutdown_on_gpu_fault", true);
  cfg.cell_names = plaif_vision_container::LoadRobotCellsFromConfigDir(cfg.config_dir, {"robot_1", "robot_2"});
  cfg.session.cell_names = cfg.cell_names;
  return cfg;
}

}

auto main(int argc,
          char** argv) -> int {
  rclcpp::init(argc, argv);
  auto logger = plaif::logger::Configure("plaif_vision_container");
  const std::string default_config_dir(PLAIF_STEAM_CONFIG_DIR);
  const auto cfg = LoadConfigFromParameters(default_config_dir);

  LogInfo("plaif_vision_container starting config_dir={} action={} stubs={} cancel_deadline_ms={}", cfg.config_dir, plaif_vision_container::kRequestRouteActionName, cfg.use_logging_stubs,
          cfg.cancel_deadline_ms);
  auto node = std::make_shared<plaif_vision_container::RequestRouteServer>(cfg);
  rclcpp::spin(node);
  const bool restart_requested = node->RestartRequested();
  node.reset();
  LogInfo("plaif_vision_container stopped restart_requested={}", restart_requested);
  logger->flush();
  rclcpp::shutdown();
  return restart_requested ? 1 : 0;
}
