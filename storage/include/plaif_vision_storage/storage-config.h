#pragma once

#include <cstdint>
#include <string>

namespace plaif::storage {

struct StorageConfig final {
  std::string   name{"plaif_vision_storage"};
  std::uint32_t max_slots{16};
  std::uint64_t max_block_bytes{67108864};
};

}
