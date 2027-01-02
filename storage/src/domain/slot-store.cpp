#include "slot-store.h"

#include <unistd.h>

#include <atomic>
#include <cstddef>
#include <cstring>

namespace plaif::storage::domain {

SlotStore::SlotStore(std::uint32_t max_slots,
                     std::uint64_t max_block_bytes)
    : max_slots_(max_slots),
      max_block_bytes_(max_block_bytes),
      storage_id_([]() -> std::uint64_t {
        static std::atomic<std::uint32_t> seq{0U};
        std::uint32_t                     val = 0U;
        while (val == 0U) {
          val = seq.fetch_add(1U, std::memory_order_relaxed) + 1U;
        }
        const auto pid = static_cast<std::uint64_t>(static_cast<std::uint32_t>(::getpid()));
        return (pid << 32U) | static_cast<std::uint64_t>(val);
      }()) {}

SlotStore::~SlotStore() { Deinitialize(); }

auto SlotStore::Allocate(std::uint64_t bytes) -> std::optional<BlockId> {
  std::lock_guard<std::mutex> lock(mtx_);
  if (state_ != StoreState::kUninitialized || max_slots_ == 0U || max_block_bytes_ == 0ULL || bytes == 0ULL || bytes > max_block_bytes_ ||
      reservations_.size() >= static_cast<std::size_t>(max_slots_)) {
    return std::nullopt;
  }

  const auto id = static_cast<BlockId>(reservations_.size());
  reservations_.push_back(bytes);
  return id;
}

auto SlotStore::Initialize() -> bool {
  std::lock_guard<std::mutex> lock(mtx_);
  if (state_ != StoreState::kUninitialized || max_slots_ == 0U || max_block_bytes_ == 0ULL) {
    return false;
  }

  ++epoch_gen_;
  if (epoch_gen_ == 0ULL) {
    ++epoch_gen_;
  }

  slots_.clear();
  slots_.reserve(reservations_.size());
  for (std::size_t idx = 0U; idx < reservations_.size(); ++idx) {
    BlockSlot slot;
    slot.buf.assign(static_cast<std::size_t>(reservations_[idx]), 0U);
    slot.key = "blk://" + std::to_string(storage_id_) + ":" + std::to_string(idx) + ":" + std::to_string(epoch_gen_);
    slots_.push_back(std::move(slot));
  }

  state_ = StoreState::kInitialized;
  return true;
}

auto SlotStore::Deinitialize() -> void {
  std::lock_guard<std::mutex> lock(mtx_);
  if (state_ == StoreState::kUninitialized) {
    return;
  }
  slots_.clear();
  reservations_.clear();
  state_ = StoreState::kUninitialized;
}

auto SlotStore::GetHandle(BlockId id) const -> std::optional<BlockHandle> {
  std::lock_guard<std::mutex> lock(mtx_);
  if (state_ != StoreState::kInitialized || static_cast<std::size_t>(id) >= slots_.size()) {
    return std::nullopt;
  }

  const BlockSlot& slot = slots_[static_cast<std::size_t>(id)];
  return BlockHandle{slot.key, static_cast<std::uint64_t>(slot.buf.size())};
}

auto SlotStore::WriteSlot(const BlockHandle& handle,
                          ConstByteSpan      src) -> BlockStatus {
  if (handle.key.empty() || handle.bytes == 0ULL || src.data == nullptr || handle.bytes > max_block_bytes_) {
    return BlockStatus::kInvalidArg;
  }
  if (src.bytes != handle.bytes) {
    return BlockStatus::kSizeMismatch;
  }

  std::lock_guard<std::mutex> lock(mtx_);
  BlockSlot*                  slot   = nullptr;
  const BlockStatus           status = FindSlotLocked(handle, slot);
  if (status != BlockStatus::kOk) {
    return status;
  }

  std::memcpy(slot->buf.data(), src.data, slot->buf.size());
  return BlockStatus::kOk;
}

auto SlotStore::ReadSlot(const BlockHandle&         handle,
                         std::vector<std::uint8_t>& dst) -> BlockStatus {
  if (handle.key.empty() || handle.bytes == 0ULL || handle.bytes > max_block_bytes_) {
    return BlockStatus::kInvalidArg;
  }

  std::lock_guard<std::mutex> lock(mtx_);
  BlockSlot*                  slot   = nullptr;
  const BlockStatus           status = FindSlotLocked(handle, slot);
  if (status != BlockStatus::kOk) {
    return status;
  }

  dst = slot->buf;
  return BlockStatus::kOk;
}

auto SlotStore::FindSlotLocked(const BlockHandle& handle,
                               BlockSlot*&        out) -> BlockStatus {
  if (state_ != StoreState::kInitialized) {
    return BlockStatus::kUnavailable;
  }

  for (BlockSlot& slot : slots_) {
    if (slot.key != handle.key) {
      continue;
    }
    if (static_cast<std::uint64_t>(slot.buf.size()) != handle.bytes) {
      return BlockStatus::kSizeMismatch;
    }
    out = &slot;
    return BlockStatus::kOk;
  }

  return BlockStatus::kNotFound;
}

}
