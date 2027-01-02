#pragma once

#include <plaif_vision_storage/interface/block-storage.h>
#include <plaif_vision_storage/plaif-vision-storage-export.h>

#include <cstdint>

namespace plaif::storage {

class PLAIF_VISION_STORAGE_EXPORT IBlockAccessor {
 public:
  virtual ~IBlockAccessor() = default;

  [[nodiscard]] virtual auto Write(const BlockHandle& handle,
                                   ConstByteSpan      src,
                                   std::int64_t       timeout_ms) -> BlockStatus = 0;
  [[nodiscard]] virtual auto Read(const BlockHandle& handle,
                                  MutableByteSpan    dst,
                                  std::int64_t       timeout_ms) -> BlockStatus  = 0;
};

}
