#include "segmentation-endpoint/segmentation-endpoint-ros2.h"

#include <plaif_logger/logger.h>
#include <plaif_vision_storage/block-storage-factory.h>
#include <plaif_vision_storage/storage-config.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <plaif_vision_msgs/srv/query_payload_size.hpp>
#include <plaif_vision_msgs/srv/request_segmentation.hpp>
#include <rclcpp/rclcpp.hpp>
#include <utility>
#include <vector>

#include "segmentation-endpoint/segmentation-endpoint-ros2-impl.h"

namespace vision::ros2 {

namespace {

constexpr const char*   kQueryPayloadSizeService = "vision/segmentation/query_payload_size";
constexpr const char*   kSegmentService          = "vision/segmentation/segment";
constexpr std::uint64_t kMaskPayloadBytes        = 1024u;
constexpr std::uint8_t  kVisionShmError          = 41u;
constexpr std::int64_t  kStorageTimeoutMs        = 5000;
constexpr std::byte     kMaskStubByte{0x5E};
const std::uint64_t     kMaxBlockBytes = plaif::storage::StorageConfig{}.max_block_bytes;

} // namespace

SegmentationEndpointRos2::Impl::Impl(rclcpp::Node& node)
    : cb_group_(node.create_callback_group(rclcpp::CallbackGroupType::Reentrant)),
      accessor_cb_group_(node.create_callback_group(rclcpp::CallbackGroupType::Reentrant)),
      accessor_(plaif::storage::BlockStorageFactory::CreateAccessor(node,
                                                                    plaif::storage::StorageConfig{},
                                                                    accessor_cb_group_)) {
  size_service_ = node.create_service<QueryPayloadSizeSrv>(
      kQueryPayloadSizeService,
      [](const std::shared_ptr<QueryPayloadSizeSrv::Request>& req, const std::shared_ptr<QueryPayloadSizeSrv::Response>& resp) { HandleQueryPayloadSize(req, resp); },
      rclcpp::ServicesQoS(),
      cb_group_);

  std::weak_ptr<plaif::storage::IBlockAccessor> weak_accessor = accessor_;
  segment_service_                                            = node.create_service<RequestSegmentationSrv>(
      kSegmentService,
      [weak_accessor](const std::shared_ptr<RequestSegmentationSrv::Request>& req, const std::shared_ptr<RequestSegmentationSrv::Response>& resp) { HandleSegment(weak_accessor, req, resp); },
      rclcpp::ServicesQoS(),
      cb_group_);

  LogInfo("segmentation 서비스 서버 시작 : {}, {}", kQueryPayloadSizeService, kSegmentService);
}

SegmentationEndpointRos2::Impl::~Impl() {
  auto segment_service   = std::move(segment_service_);
  auto size_service      = std::move(size_service_);
  auto accessor          = std::move(accessor_);
  auto accessor_cb_group = std::move(accessor_cb_group_);
  auto cb_group          = std::move(cb_group_);
  segment_service.reset();
  size_service.reset();
  accessor.reset();
  accessor_cb_group.reset();
  cb_group.reset();
  LogInfo("segmentation 서비스 서버 종료");
}

auto SegmentationEndpointRos2::Impl::HandleQueryPayloadSize(const std::shared_ptr<QueryPayloadSizeSrv::Request>&,
                                                            const std::shared_ptr<QueryPayloadSizeSrv::Response>& resp) -> void {
  resp->error_code = 0u;
  resp->bytes      = kMaskPayloadBytes;
  LogInfo("segmentation payload size 요청 수신 : bytes {}", resp->bytes);
}

auto SegmentationEndpointRos2::Impl::HandleSegment(const std::weak_ptr<plaif::storage::IBlockAccessor>&     weak_accessor,
                                                   const std::shared_ptr<RequestSegmentationSrv::Request>&  req,
                                                   const std::shared_ptr<RequestSegmentationSrv::Response>& resp) -> void {
  const auto accessor = weak_accessor.lock();
  if (!accessor || req->capture_handle.key.empty() || req->mask_handle.key.empty() || req->capture_handle.bytes == 0u || req->mask_handle.bytes == 0u || req->capture_handle.bytes > kMaxBlockBytes ||
      req->mask_handle.bytes > kMaxBlockBytes) {
    resp->error_code = kVisionShmError;
    LogWarning("segmentation 프레임 접근 실패 : seat_id {}, capture_key {}, capture_bytes {}, mask_key {}, mask_bytes {}",
               req->seat_id,
               req->capture_handle.key,
               req->capture_handle.bytes,
               req->mask_handle.key,
               req->mask_handle.bytes);
    return;
  }
  if (req->capture_handle.key == req->mask_handle.key) {
    resp->error_code = kVisionShmError;
    LogWarning("segmentation 프레임 키 중복 : seat_id {}, capture_key {}, mask_key {}", req->seat_id, req->capture_handle.key, req->mask_handle.key);
    return;
  }
  std::vector<std::byte> cap_buf(static_cast<std::size_t>(req->capture_handle.bytes));
  const auto             cap_status =
      accessor->Read(plaif::storage::BlockHandle{req->capture_handle.key, req->capture_handle.bytes}, plaif::storage::MutableByteSpan{cap_buf.data(), req->capture_handle.bytes}, kStorageTimeoutMs);
  if (cap_status != plaif::storage::BlockStatus::kOk) {
    resp->error_code = kVisionShmError;
    LogWarning("segmentation 프레임 접근 실패 : seat_id {}, capture_key {}, capture_bytes {}, mask_key {}, mask_bytes {}, status {}",
               req->seat_id,
               req->capture_handle.key,
               req->capture_handle.bytes,
               req->mask_handle.key,
               req->mask_handle.bytes,
               static_cast<unsigned>(cap_status));
    return;
  }
  const std::vector<std::byte> mask_buf(static_cast<std::size_t>(req->mask_handle.bytes), kMaskStubByte);
  const auto                   mask_status =
      accessor->Write(plaif::storage::BlockHandle{req->mask_handle.key, req->mask_handle.bytes}, plaif::storage::ConstByteSpan{mask_buf.data(), req->mask_handle.bytes}, kStorageTimeoutMs);
  if (mask_status != plaif::storage::BlockStatus::kOk) {
    resp->error_code = kVisionShmError;
    LogWarning("segmentation 프레임 접근 실패 : seat_id {}, capture_key {}, capture_bytes {}, mask_key {}, mask_bytes {}, status {}",
               req->seat_id,
               req->capture_handle.key,
               req->capture_handle.bytes,
               req->mask_handle.key,
               req->mask_handle.bytes,
               static_cast<unsigned>(mask_status));
    return;
  }
  resp->error_code = 0u;
  LogInfo("segmentation 검출 요청 수신 : seat_id {}, capture_key {}, capture_bytes {}, mask_key {}, mask_bytes {}",
          req->seat_id,
          req->capture_handle.key,
          req->capture_handle.bytes,
          req->mask_handle.key,
          req->mask_handle.bytes);
}

SegmentationEndpointRos2::SegmentationEndpointRos2(rclcpp::Node& node)
    : impl_(std::make_unique<Impl>(node)) {}

SegmentationEndpointRos2::~SegmentationEndpointRos2() = default;

} // namespace vision::ros2
