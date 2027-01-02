#pragma once

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "plaif_vision_storage/interface/block-storage.h"

namespace plaif::storage::domain {

enum class StoreState : std::uint8_t {
  kUninitialized = 0,
  kInitialized   = 1,
};

struct BlockSlot final {
  std::vector<std::uint8_t> buf;
  std::string               key;
};

class SlotStore final : public IBlockStorage {
 public:
  SlotStore(std::uint32_t max_slots,
            std::uint64_t max_block_bytes);
  ~SlotStore() override;

  SlotStore(const SlotStore&)                    = delete;
  auto operator=(const SlotStore&) -> SlotStore& = delete;
  SlotStore(SlotStore&&)                         = delete;
  auto operator=(SlotStore&&) -> SlotStore&      = delete;

  [[nodiscard]] auto Allocate(std::uint64_t bytes) -> std::optional<BlockId> override;
  [[nodiscard]] auto Initialize() -> bool override;
  auto               Deinitialize() -> void override;
  [[nodiscard]] auto GetHandle(BlockId id) const -> std::optional<BlockHandle> override;

  [[nodiscard]] auto WriteSlot(const BlockHandle& handle,
                               ConstByteSpan      src) -> BlockStatus;
  [[nodiscard]] auto ReadSlot(const BlockHandle&         handle,
                              std::vector<std::uint8_t>& dst) -> BlockStatus;

 private:
  [[nodiscard]] auto FindSlotLocked(const BlockHandle& handle,
                                    BlockSlot*&        out) -> BlockStatus;

  const std::uint32_t max_slots_;
  const std::uint64_t max_block_bytes_;
  const std::uint64_t storage_id_;

  mutable std::mutex         mtx_;
  StoreState                 state_{StoreState::kUninitialized};
  std::uint64_t              epoch_gen_{0ULL};
  std::vector<std::uint64_t> reservations_;
  std::vector<BlockSlot>     slots_;
};

}
