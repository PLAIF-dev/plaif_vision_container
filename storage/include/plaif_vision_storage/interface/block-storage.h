#pragma once

#include <plaif_vision_storage/plaif-vision-storage-export.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace plaif::storage {

using BlockId = std::uint32_t;

struct BlockHandle final {
  std::string   key;
  std::uint64_t bytes{0};
};

struct ConstByteSpan final {
  const std::byte* data{nullptr};
  std::uint64_t    bytes{0};
};

struct MutableByteSpan final {
  std::byte*    data{nullptr};
  std::uint64_t bytes{0};
};

enum class BlockStatus : std::uint8_t {
  kOk           = 0,
  kInvalidArg   = 1,
  kNotFound     = 2,
  kSizeMismatch = 3,
  kBusy         = 4,
  kTimeout      = 5,
  kUnavailable  = 6,
  kInternal     = 7,
};

class PLAIF_VISION_STORAGE_EXPORT IBlockStorage {
 public:
  virtual ~IBlockStorage() = default;

  [[nodiscard]] virtual auto Allocate(std::uint64_t bytes) -> std::optional<BlockId>   = 0;
  [[nodiscard]] virtual auto Initialize() -> bool                                      = 0;
  virtual auto               Deinitialize() -> void                                    = 0;
  [[nodiscard]] virtual auto GetHandle(BlockId id) const -> std::optional<BlockHandle> = 0;
};

}
