#include "polishing-endpoint/polishing-endpoint-ros2.h"

#include <plaif_logger/logger.h>
#include <plaif_vision_storage/block-storage-factory.h>
#include <plaif_vision_storage/storage-config.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <plaif_steam_msgs/msg/cell_route.hpp>
#include <plaif_vision_msgs/srv/request_polishing.hpp>
#include <rclcpp/rclcpp.hpp>
#include <utility>
#include <vector>

#include "polishing-endpoint/polishing-endpoint-ros2-impl.h"

namespace vision::ros2 {

namespace {

using CellRouteMsg = plaif_steam_msgs::msg::CellRoute;

constexpr const char*  kPlanService      = "vision/polishing/plan";
constexpr std::uint8_t kVisionShmError   = 41u;
constexpr std::int64_t kStorageTimeoutMs = 5000;
const std::uint64_t    kMaxBlockBytes    = plaif::storage::StorageConfig{}.max_block_bytes;

} // namespace

PolishingEndpointRos2::Impl::Impl(rclcpp::Node& node)
    : cb_group_(node.create_callback_group(rclcpp::CallbackGroupType::Reentrant)),
      accessor_cb_group_(node.create_callback_group(rclcpp::CallbackGroupType::Reentrant)),
      accessor_(plaif::storage::BlockStorageFactory::CreateAccessor(node,
                                                                    plaif::storage::StorageConfig{},
                                                                    accessor_cb_group_)) {
  std::weak_ptr<plaif::storage::IBlockAccessor> weak_accessor = accessor_;
  plan_service_                                               = node.create_service<RequestPolishingSrv>(
      kPlanService,
      [weak_accessor](const std::shared_ptr<RequestPolishingSrv::Request>& req, const std::shared_ptr<RequestPolishingSrv::Response>& resp) { HandlePlan(weak_accessor, req, resp); },
      rclcpp::ServicesQoS(),
      cb_group_);

  LogInfo("polishing 서비스 서버 시작 : {}", kPlanService);
}

PolishingEndpointRos2::Impl::~Impl() {
  auto plan_service      = std::move(plan_service_);
  auto accessor          = std::move(accessor_);
  auto accessor_cb_group = std::move(accessor_cb_group_);
  auto cb_group          = std::move(cb_group_);
  plan_service.reset();
  accessor.reset();
  accessor_cb_group.reset();
  cb_group.reset();
  LogInfo("polishing 서비스 서버 종료");
}

auto PolishingEndpointRos2::Impl::HandlePlan(const std::weak_ptr<plaif::storage::IBlockAccessor>&  weak_accessor,
                                             const std::shared_ptr<RequestPolishingSrv::Request>&  req,
                                             const std::shared_ptr<RequestPolishingSrv::Response>& resp) -> void {
  const auto accessor = weak_accessor.lock();
  if (!accessor || req->capture_handle.key.empty() || req->mask_handle.key.empty() || req->capture_handle.bytes == 0u || req->mask_handle.bytes == 0u || req->capture_handle.bytes > kMaxBlockBytes ||
      req->mask_handle.bytes > kMaxBlockBytes) {
    resp->error_code = kVisionShmError;
    LogWarning("polishing 프레임 접근 실패 : seat_id {}, capture_key {}, capture_bytes {}, mask_key {}, mask_bytes {}",
               req->seat.seat_id,
               req->capture_handle.key,
               req->capture_handle.bytes,
               req->mask_handle.key,
               req->mask_handle.bytes);
    return;
  }
  if (req->capture_handle.key == req->mask_handle.key) {
    resp->error_code = kVisionShmError;
    LogWarning("polishing 프레임 키 중복 : seat_id {}, capture_key {}, mask_key {}", req->seat.seat_id, req->capture_handle.key, req->mask_handle.key);
    return;
  }
  std::vector<std::byte> cap_buf(static_cast<std::size_t>(req->capture_handle.bytes));
  const auto             cap_status =
      accessor->Read(plaif::storage::BlockHandle{req->capture_handle.key, req->capture_handle.bytes}, plaif::storage::MutableByteSpan{cap_buf.data(), req->capture_handle.bytes}, kStorageTimeoutMs);
  if (cap_status != plaif::storage::BlockStatus::kOk) {
    resp->error_code = kVisionShmError;
    LogWarning("polishing 프레임 접근 실패 : seat_id {}, capture_key {}, capture_bytes {}, mask_key {}, mask_bytes {}, status {}",
               req->seat.seat_id,
               req->capture_handle.key,
               req->capture_handle.bytes,
               req->mask_handle.key,
               req->mask_handle.bytes,
               static_cast<unsigned>(cap_status));
    return;
  }
  std::vector<std::byte> mask_buf(static_cast<std::size_t>(req->mask_handle.bytes));
  const auto             mask_status =
      accessor->Read(plaif::storage::BlockHandle{req->mask_handle.key, req->mask_handle.bytes}, plaif::storage::MutableByteSpan{mask_buf.data(), req->mask_handle.bytes}, kStorageTimeoutMs);
  if (mask_status != plaif::storage::BlockStatus::kOk) {
    resp->error_code = kVisionShmError;
    LogWarning("polishing 프레임 접근 실패 : seat_id {}, capture_key {}, capture_bytes {}, mask_key {}, mask_bytes {}, status {}",
               req->seat.seat_id,
               req->capture_handle.key,
               req->capture_handle.bytes,
               req->mask_handle.key,
               req->mask_handle.bytes,
               static_cast<unsigned>(mask_status));
    return;
  }
  resp->error_code = 0u;
  CellRouteMsg r1;
  r1.cell       = "robot_1";
  r1.route_json = R"({"columns":[]})";
  CellRouteMsg r2;
  r2.cell       = "robot_2";
  r2.route_json = R"({"columns":[]})";
  resp->routes.push_back(std::move(r1));
  resp->routes.push_back(std::move(r2));
  LogInfo("polishing 경로 요청 수신 : seat_id {}, model {}, drive_type {}, side {}, material {}, capture_key {}, capture_bytes {}, mask_key {}, mask_bytes {}",
          req->seat.seat_id,
          static_cast<unsigned>(req->seat.model),
          static_cast<unsigned>(req->seat.drive_type),
          static_cast<unsigned>(req->seat.side),
          static_cast<unsigned>(req->seat.material),
          req->capture_handle.key,
          req->capture_handle.bytes,
          req->mask_handle.key,
          req->mask_handle.bytes);
}

PolishingEndpointRos2::PolishingEndpointRos2(rclcpp::Node& node)
    : impl_(std::make_unique<Impl>(node)) {}

PolishingEndpointRos2::~PolishingEndpointRos2() = default;

} // namespace vision::ros2
