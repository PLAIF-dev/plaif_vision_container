#include "infra/storage/block-accessor.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <future>
#include <limits>
#include <memory>
#include <utility>

#include "infra/storage/block-storage.h"

namespace plaif::storage::infra {

BlockAccessor::BlockAccessor(rclcpp::Node&                          node,
                             StorageConfig                          cfg,
                             std::shared_ptr<rclcpp::CallbackGroup> cb_group)
    : cfg_(std::move(cfg)),
      valid_cfg_(BlockStorage::IsValidConfig(cfg_)) {
  if (!valid_cfg_) {
    return;
  }
  cb_group_     = cb_group ? std::move(cb_group) : node.create_callback_group(rclcpp::CallbackGroupType::Reentrant);
  write_client_ = node.create_client<WriteBlockSrv>(cfg_.name + "/write", rclcpp::ServicesQoS(), cb_group_);
  read_client_  = node.create_client<ReadBlockSrv>(cfg_.name + "/read", rclcpp::ServicesQoS(), cb_group_);
}

BlockAccessor::~BlockAccessor() {
  auto read_client  = std::move(read_client_);
  auto write_client = std::move(write_client_);
  auto cb_group     = std::move(cb_group_);
  read_client.reset();
  write_client.reset();
  cb_group.reset();
}

auto BlockAccessor::Write(const BlockHandle& handle,
                          ConstByteSpan      src,
                          std::int64_t       timeout_ms) -> BlockStatus {
  if (timeout_ms <= 0 || handle.key.empty() || handle.bytes == 0ULL || src.data == nullptr) {
    return BlockStatus::kInvalidArg;
  }
  if (src.bytes != handle.bytes) {
    return BlockStatus::kSizeMismatch;
  }
  if (!valid_cfg_ || !write_client_) {
    return BlockStatus::kUnavailable;
  }
  if (handle.bytes > cfg_.max_block_bytes || handle.bytes > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max())) {
    return BlockStatus::kInvalidArg;
  }

  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  if (!write_client_->wait_for_service(std::chrono::milliseconds(timeout_ms))) {
    return BlockStatus::kUnavailable;
  }
  const auto remaining = deadline - std::chrono::steady_clock::now();
  if (remaining <= std::chrono::steady_clock::duration::zero()) {
    return BlockStatus::kTimeout;
  }

  auto req            = std::make_shared<WriteBlockSrv::Request>();
  req->key            = handle.key;
  req->expected_bytes = handle.bytes;
  const auto copy_len = static_cast<std::size_t>(src.bytes);
  req->payload.resize(copy_len);
  std::memcpy(req->payload.data(), src.data, copy_len);

  auto fut = write_client_->async_send_request(req);
  if (fut.wait_for(remaining) != std::future_status::ready) {
    write_client_->remove_pending_request(fut.request_id);
    return BlockStatus::kTimeout;
  }

  const auto resp = fut.get();
  if (!resp) {
    return BlockStatus::kInternal;
  }
  return resp->status <= static_cast<std::uint8_t>(BlockStatus::kInternal) ? static_cast<BlockStatus>(resp->status) : BlockStatus::kInternal;
}

auto BlockAccessor::Read(const BlockHandle& handle,
                         MutableByteSpan    dst,
                         std::int64_t       timeout_ms) -> BlockStatus {
  if (timeout_ms <= 0 || handle.key.empty() || handle.bytes == 0ULL || dst.data == nullptr) {
    return BlockStatus::kInvalidArg;
  }
  if (dst.bytes != handle.bytes) {
    return BlockStatus::kSizeMismatch;
  }
  if (!valid_cfg_ || !read_client_) {
    return BlockStatus::kUnavailable;
  }
  if (handle.bytes > cfg_.max_block_bytes || handle.bytes > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max())) {
    return BlockStatus::kInvalidArg;
  }

  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  if (!read_client_->wait_for_service(std::chrono::milliseconds(timeout_ms))) {
    return BlockStatus::kUnavailable;
  }
  const auto remaining = deadline - std::chrono::steady_clock::now();
  if (remaining <= std::chrono::steady_clock::duration::zero()) {
    return BlockStatus::kTimeout;
  }

  auto req            = std::make_shared<ReadBlockSrv::Request>();
  req->key            = handle.key;
  req->expected_bytes = handle.bytes;

  auto fut = read_client_->async_send_request(req);
  if (fut.wait_for(remaining) != std::future_status::ready) {
    read_client_->remove_pending_request(fut.request_id);
    return BlockStatus::kTimeout;
  }

  const auto resp = fut.get();
  if (!resp) {
    return BlockStatus::kInternal;
  }

  const BlockStatus status = resp->status <= static_cast<std::uint8_t>(BlockStatus::kInternal) ? static_cast<BlockStatus>(resp->status) : BlockStatus::kInternal;
  if (status != BlockStatus::kOk) {
    return status;
  }
  if (static_cast<std::uint64_t>(resp->payload.size()) != handle.bytes) {
    return BlockStatus::kSizeMismatch;
  }
  std::memcpy(dst.data, resp->payload.data(), resp->payload.size());
  return BlockStatus::kOk;
}

}
