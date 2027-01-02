#pragma once

#include <memory>
#include <plaif_vision_msgs/srv/request_polishing.hpp>
#include <rclcpp/rclcpp.hpp>

#include "client/polishing-client-ros2.h"

namespace vision::ros2 {

class PolishingClientRos2::Impl final {
 public:
  Impl(rclcpp::Node&                          node,
       std::shared_ptr<rclcpp::CallbackGroup> cb_group);
  ~Impl();

  auto RequestPolishing(const PolishingRequest& req) -> ClientResponse<PolishingResponse>;

 private:
  using RequestPolishingSrv = plaif_vision_msgs::srv::RequestPolishing;

  rclcpp::Client<RequestPolishingSrv>::SharedPtr plan_client_;
};

} // namespace vision::ros2
