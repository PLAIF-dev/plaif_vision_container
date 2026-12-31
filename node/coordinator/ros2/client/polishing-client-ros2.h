#pragma once

#include <memory>

#include "polishing-client.h"

namespace rclcpp {
class CallbackGroup;
class Node;
} // namespace rclcpp

namespace vision::ros2 {

struct PolishingClientRos2Impl;

class PolishingClientRos2 final : public IPolishingClient {
 public:
  PolishingClientRos2(rclcpp::Node&                          node,
                      std::shared_ptr<rclcpp::CallbackGroup> cb_group);
  ~PolishingClientRos2() override;

  PolishingClientRos2(const PolishingClientRos2&)                    = delete;
  auto operator=(const PolishingClientRos2&) -> PolishingClientRos2& = delete;
  PolishingClientRos2(PolishingClientRos2&&)                         = delete;
  auto operator=(PolishingClientRos2&&) -> PolishingClientRos2&      = delete;

  [[nodiscard]] auto RequestPolishing(const PolishingRequest& req) -> ClientResponse<PolishingResponse> override;

 private:
  std::shared_ptr<PolishingClientRos2Impl> impl_;
};

} // namespace vision::ros2
