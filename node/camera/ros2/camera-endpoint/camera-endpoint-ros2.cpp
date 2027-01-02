#include "camera-endpoint/camera-endpoint-ros2.h"

#include <plaif_logger/logger.h>
#include <plaif_vision_storage/block-storage-factory.h>
#include <plaif_vision_storage/storage-config.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <plaif_vision_msgs/srv/query_payload_size.hpp>
#include <plaif_vision_msgs/srv/request_capture.hpp>
#include <rclcpp/rclcpp.hpp>
#include <utility>
#include <vector>

#include "camera-endpoint/camera-endpoint-ros2-impl.h"

namespace vision::ros2 {

namespace {

constexpr const char*   kQueryPayloadSizeService = "vision/camera/query_payload_size";
constexpr const char*   kCaptureService          = "vision/camera/capture";
constexpr std::uint64_t kCapturePayloadBytes     = 4096u;
constexpr std::uint8_t  kVisionShmError          = 41u;
constexpr std::int64_t  kStorageTimeoutMs        = 5000;
constexpr std::byte     kCaptureStubByte{0xCA};
const std::uint64_t     kMaxBlockBytes = plaif::storage::StorageConfig{}.max_block_bytes;

} // namespace

CameraEndpointRos2::Impl::Impl(rclcpp::Node& node)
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
  capture_service_                                            = node.create_service<RequestCaptureSrv>(
      kCaptureService,
      [weak_accessor](const std::shared_ptr<RequestCaptureSrv::Request>& req, const std::shared_ptr<RequestCaptureSrv::Response>& resp) { HandleCapture(weak_accessor, req, resp); },
      rclcpp::ServicesQoS(),
      cb_group_);

  LogInfo("camera 서비스 서버 시작 : {}, {}", kQueryPayloadSizeService, kCaptureService);
}

CameraEndpointRos2::Impl::~Impl() {
  auto capture_service   = std::move(capture_service_);
  auto size_service      = std::move(size_service_);
  auto accessor          = std::move(accessor_);
  auto accessor_cb_group = std::move(accessor_cb_group_);
  auto cb_group          = std::move(cb_group_);
  capture_service.reset();
  size_service.reset();
  accessor.reset();
  accessor_cb_group.reset();
  cb_group.reset();
  LogInfo("camera 서비스 서버 종료");
}

auto CameraEndpointRos2::Impl::HandleQueryPayloadSize(const std::shared_ptr<QueryPayloadSizeSrv::Request>&,
                                                      const std::shared_ptr<QueryPayloadSizeSrv::Response>& resp) -> void {
  resp->error_code = 0u;
  resp->bytes      = kCapturePayloadBytes;
  LogInfo("camera payload size 요청 수신 : bytes {}", resp->bytes);
}

auto CameraEndpointRos2::Impl::HandleCapture(const std::weak_ptr<plaif::storage::IBlockAccessor>& weak_accessor,
                                             const std::shared_ptr<RequestCaptureSrv::Request>&   req,
                                             const std::shared_ptr<RequestCaptureSrv::Response>&  resp) -> void {
  const auto accessor = weak_accessor.lock();
  if (!accessor || req->capture_handle.key.empty() || req->capture_handle.bytes == 0u || req->capture_handle.bytes > kMaxBlockBytes) {
    resp->error_code = kVisionShmError;
    LogWarning("camera 촬영 프레임 쓰기 실패 : seat_id {}, capture_key {}, capture_bytes {}", req->seat_id, req->capture_handle.key, req->capture_handle.bytes);
    return;
  }
  const std::vector<std::byte> payload(static_cast<std::size_t>(req->capture_handle.bytes), kCaptureStubByte);
  const auto                   status =
      accessor->Write(plaif::storage::BlockHandle{req->capture_handle.key, req->capture_handle.bytes}, plaif::storage::ConstByteSpan{payload.data(), req->capture_handle.bytes}, kStorageTimeoutMs);
  if (status != plaif::storage::BlockStatus::kOk) {
    resp->error_code = kVisionShmError;
    LogWarning("camera 촬영 프레임 쓰기 실패 : seat_id {}, capture_key {}, capture_bytes {}, status {}",
               req->seat_id,
               req->capture_handle.key,
               req->capture_handle.bytes,
               static_cast<unsigned>(status));

    return;
  }

  resp->error_code = 0u;
  LogInfo("camera 촬영 요청 수신 : seat_id {}, capture_key {}, capture_bytes {}", req->seat_id, req->capture_handle.key, req->capture_handle.bytes);
}

CameraEndpointRos2::CameraEndpointRos2(rclcpp::Node& node)
    : impl_(std::make_unique<Impl>(node)) {}

CameraEndpointRos2::~CameraEndpointRos2() = default;

} // namespace vision::ros2
