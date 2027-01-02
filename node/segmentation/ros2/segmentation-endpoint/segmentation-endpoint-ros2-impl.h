#pragma once

#include <plaif_vision_storage/interface/block-accessor.h>

#include <memory>
#include <plaif_vision_msgs/srv/query_payload_size.hpp>
#include <plaif_vision_msgs/srv/request_segmentation.hpp>
#include <rclcpp/rclcpp.hpp>

#include "segmentation-endpoint/segmentation-endpoint-ros2.h"

namespace vision::ros2 {

class SegmentationEndpointRos2::Impl final {
 public:
  explicit Impl(rclcpp::Node& node);
  ~Impl();

 private:
  using QueryPayloadSizeSrv    = plaif_vision_msgs::srv::QueryPayloadSize;
  using RequestSegmentationSrv = plaif_vision_msgs::srv::RequestSegmentation;

  static auto HandleQueryPayloadSize(const std::shared_ptr<QueryPayloadSizeSrv::Request>&  req,
                                     const std::shared_ptr<QueryPayloadSizeSrv::Response>& resp) -> void;
  static auto HandleSegment(const std::weak_ptr<plaif::storage::IBlockAccessor>&     weak_accessor,
                            const std::shared_ptr<RequestSegmentationSrv::Request>&  req,
                            const std::shared_ptr<RequestSegmentationSrv::Response>& resp) -> void;

  rclcpp::CallbackGroup::SharedPtr                   cb_group_;
  rclcpp::CallbackGroup::SharedPtr                   accessor_cb_group_;
  std::shared_ptr<plaif::storage::IBlockAccessor>    accessor_;
  rclcpp::Service<QueryPayloadSizeSrv>::SharedPtr    size_service_;
  rclcpp::Service<RequestSegmentationSrv>::SharedPtr segment_service_;
};

} // namespace vision::ros2
