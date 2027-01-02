#include "infra/storage/block-storage.h"

#include <rmw/validate_full_topic_name.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "domain/slot-store.h"

namespace plaif::storage::infra {

auto BlockStorage::IsValidConfig(const StorageConfig& cfg) -> bool {
  if (cfg.name.empty() || cfg.max_slots == 0U || cfg.max_block_bytes == 0ULL) {
    return false;
  }
  const std::string fqn = (cfg.name.front() == '/' ? cfg.name : "/" + cfg.name) + "/write";
  int               res = RMW_TOPIC_INVALID_IS_EMPTY_STRING;
  return rmw_validate_full_topic_name(fqn.c_str(), &res, nullptr) == RMW_RET_OK && res == RMW_TOPIC_VALID;
}

BlockStorage::BlockStorage(rclcpp::Node&                          node,
                           StorageConfig                          cfg,
                           std::shared_ptr<rclcpp::CallbackGroup> cb_group)
    : cfg_(std::move(cfg)),
      valid_cfg_(IsValidConfig(cfg_)) {
  if (!valid_cfg_) {
    return;
  }
  store_    = std::make_shared<domain::SlotStore>(cfg_.max_slots, cfg_.max_block_bytes);
  cb_group_ = cb_group ? std::move(cb_group) : node.create_callback_group(rclcpp::CallbackGroupType::Reentrant);

  std::weak_ptr<domain::SlotStore> weak_store = store_;

  write_service_ = node.create_service<WriteBlockSrv>(
      cfg_.name + "/write",
      [weak_store](const std::shared_ptr<WriteBlockSrv::Request>& req, const std::shared_ptr<WriteBlockSrv::Response>& resp) {
        if (!resp) {
          return;
        }
        if (!req) {
          resp->status = static_cast<std::uint8_t>(BlockStatus::kInvalidArg);
          return;
        }
        const auto store = weak_store.lock();
        if (!store) {
          resp->status = static_cast<std::uint8_t>(BlockStatus::kUnavailable);
          return;
        }
        const ConstByteSpan src{req->payload.empty() ? nullptr : reinterpret_cast<const std::byte*>(req->payload.data()), static_cast<std::uint64_t>(req->payload.size())};
        resp->status = static_cast<std::uint8_t>(store->WriteSlot(BlockHandle{req->key, req->expected_bytes}, src));
      },
      rclcpp::ServicesQoS(),
      cb_group_);
  read_service_ = node.create_service<ReadBlockSrv>(
      cfg_.name + "/read",
      [weak_store](const std::shared_ptr<ReadBlockSrv::Request>& req, const std::shared_ptr<ReadBlockSrv::Response>& resp) {
        if (!resp) {
          return;
        }
        resp->payload.clear();
        if (!req) {
          resp->status = static_cast<std::uint8_t>(BlockStatus::kInvalidArg);
          return;
        }
        const auto store = weak_store.lock();
        if (!store) {
          resp->status = static_cast<std::uint8_t>(BlockStatus::kUnavailable);
          return;
        }
        const BlockStatus status = store->ReadSlot(BlockHandle{req->key, req->expected_bytes}, resp->payload);
        if (status != BlockStatus::kOk) {
          resp->payload.clear();
        }
        resp->status = static_cast<std::uint8_t>(status);
      },
      rclcpp::ServicesQoS(),
      cb_group_);
}

BlockStorage::~BlockStorage() {
  Deinitialize();
  auto write_service = std::move(write_service_);
  auto read_service  = std::move(read_service_);
  auto cb_group      = std::move(cb_group_);
  auto store         = std::move(store_);
  write_service.reset();
  read_service.reset();
  cb_group.reset();
  store.reset();
}

auto BlockStorage::Allocate(std::uint64_t bytes) -> std::optional<BlockId> {
  if (!valid_cfg_ || !store_) {
    return std::nullopt;
  }
  return store_->Allocate(bytes);
}

auto BlockStorage::Initialize() -> bool {
  if (!valid_cfg_ || !store_ || !write_service_ || !read_service_) {
    return false;
  }
  return store_->Initialize();
}

auto BlockStorage::Deinitialize() -> void {
  if (store_) {
    store_->Deinitialize();
  }
}

auto BlockStorage::GetHandle(BlockId id) const -> std::optional<BlockHandle> {
  if (!valid_cfg_ || !store_) {
    return std::nullopt;
  }
  return store_->GetHandle(id);
}

}
