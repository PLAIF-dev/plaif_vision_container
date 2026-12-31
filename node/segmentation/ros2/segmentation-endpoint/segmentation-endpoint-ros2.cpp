#include "segmentation-endpoint/segmentation-endpoint-ros2.h"

#include <plaif_logger/logger.h>

#include <cstdint>
#include <memory>
#include <plaif_vision_msgs/srv/query_payload_size.hpp>
#include <plaif_vision_msgs/srv/request_segmentation.hpp>
#include <rclcpp/rclcpp.hpp>
#include <utility>

namespace vision::ros2 {

namespace {

using QueryPayloadSizeSrv    = plaif_vision_msgs::srv::QueryPayloadSize;
using RequestSegmentationSrv = plaif_vision_msgs::srv::RequestSegmentation;

constexpr const char*   kQueryPayloadSizeService = "vision/segmentation/query_payload_size";
constexpr const char*   kSegmentService          = "vision/segmentation/segment";
constexpr std::uint64_t kMaskPayloadBytes        = 1024u;

} // namespace

struct SegmentationEndpointRos2Impl final {
  rclcpp::CallbackGroup::SharedPtr                   cb_group_;
  rclcpp::Service<QueryPayloadSizeSrv>::SharedPtr    size_service_;
  rclcpp::Service<RequestSegmentationSrv>::SharedPtr segment_service_;
};

SegmentationEndpointRos2::SegmentationEndpointRos2(rclcpp::Node& node)
    : impl_(std::make_shared<SegmentationEndpointRos2Impl>()) {
  impl_->cb_group_ = node.create_callback_group(rclcpp::CallbackGroupType::Reentrant);

  impl_->size_service_ = node.create_service<QueryPayloadSizeSrv>(
      kQueryPayloadSizeService,
      [](const std::shared_ptr<QueryPayloadSizeSrv::Request>&,
         const std::shared_ptr<QueryPayloadSizeSrv::Response>& resp) {
        resp->error_code = 0u;
        resp->bytes      = kMaskPayloadBytes;
        LogInfo("segmentation payload size 요청 수신 : bytes {}", resp->bytes);
      },
      rclcpp::ServicesQoS(),
      impl_->cb_group_);

  impl_->segment_service_ = node.create_service<RequestSegmentationSrv>(
      kSegmentService,
      [](const std::shared_ptr<RequestSegmentationSrv::Request>&  req,
         const std::shared_ptr<RequestSegmentationSrv::Response>& resp) {
        resp->error_code = 0u;
        LogInfo("segmentation 검출 요청 수신 : seat_id {}, capture_addr 0x{:x}, capture_bytes {}, mask_addr 0x{:x}, mask_bytes {}",
                req->seat_id,
                req->capture_handle.addr,
                req->capture_handle.bytes,
                req->mask_handle.addr,
                req->mask_handle.bytes);
      },
      rclcpp::ServicesQoS(),
      impl_->cb_group_);

  LogInfo("segmentation 서비스 서버 시작 : {}, {}", kQueryPayloadSizeService, kSegmentService);
}

SegmentationEndpointRos2::~SegmentationEndpointRos2() {
  auto segment_service = std::move(impl_->segment_service_);
  auto size_service    = std::move(impl_->size_service_);
  auto cb_group        = std::move(impl_->cb_group_);
  segment_service.reset();
  size_service.reset();
  cb_group.reset();
  LogInfo("segmentation 서비스 서버 종료");
}

} // namespace vision::ros2
