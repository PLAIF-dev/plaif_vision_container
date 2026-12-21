#pragma once

#include <plaif_vision_container/steam-vision-composition.h>
#include <plaif_vision_container/vision-container-ros2-export.h>

#include <cstdint>
#include <memory>
#include <plaif_steam_msgs/action/request_route.hpp>
#include <rclcpp/rclcpp.hpp>
#include <string>

namespace plaif_vision_container {

inline constexpr const char* kRequestRouteActionName = "camera/request_route";

struct RequestRouteServerCfg final {
  std::string config_dir{"/etc/plaif/pj_hyundai_steam"};
  bool use_logging_stubs{true};
  std::int64_t goal_accept_settle_ms{10};
  std::int64_t feedback_settle_ms{10};
  bool shutdown_on_gpu_fault{true};
  std::int64_t cancel_deadline_ms{kDefaultCancelDeadlineMs};
};

class RequestRouteServerImpl;

class VISION_CONTAINER_ROS2_EXPORT RequestRouteServer final : public rclcpp::Node {
 public:
  using RequestRoute = plaif_steam_msgs::action::RequestRoute;

  explicit RequestRouteServer(const SteamVisionConfig& cfg);
  explicit RequestRouteServer(const std::string& default_config_dir,
                              const rclcpp::NodeOptions& options = rclcpp::NodeOptions());
  RequestRouteServer(std::shared_ptr<VisionSession> session,
                     RequestRouteServerCfg server_cfg);
  ~RequestRouteServer() override;

  RequestRouteServer(const RequestRouteServer&) = delete;
  auto operator=(const RequestRouteServer&) -> RequestRouteServer& = delete;
  RequestRouteServer(RequestRouteServer&&) = delete;
  auto operator=(RequestRouteServer&&) -> RequestRouteServer& = delete;

  auto ActionName() const noexcept -> const char*;
  auto RestartRequested() const noexcept -> bool;

 private:
  std::shared_ptr<RequestRouteServerImpl> impl_;
};

VISION_CONTAINER_ROS2_EXPORT auto DeclareAndLoadSteamVisionConfig(rclcpp::Node& node,
                                                                  const std::string& default_config_dir) -> SteamVisionConfig;

}
