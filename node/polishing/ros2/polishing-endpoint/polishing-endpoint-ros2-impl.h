#pragma once

#include <plaif_vision_storage/interface/block-accessor.h>

#include <memory>
#include <plaif_vision_msgs/srv/request_polishing.hpp>
#include <rclcpp/rclcpp.hpp>

#include "polishing-endpoint/polishing-endpoint-ros2.h"

namespace vision::ros2 {

class PolishingEndpointRos2::Impl final {
 public:
  explicit Impl(rclcpp::Node& node);
  ~Impl();

 private:
  using RequestPolishingSrv = plaif_vision_msgs::srv::RequestPolishing;

  static auto HandlePlan(const std::weak_ptr<plaif::storage::IBlockAccessor>&  weak_accessor,
                         const std::shared_ptr<RequestPolishingSrv::Request>&  req,
                         const std::shared_ptr<RequestPolishingSrv::Response>& resp) -> void;

  rclcpp::CallbackGroup::SharedPtr                cb_group_;
  rclcpp::CallbackGroup::SharedPtr                accessor_cb_group_;
  std::shared_ptr<plaif::storage::IBlockAccessor> accessor_;
  rclcpp::Service<RequestPolishingSrv>::SharedPtr plan_service_;
};

} // namespace vision::ros2
