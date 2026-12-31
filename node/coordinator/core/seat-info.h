#pragma once

#include <cstdint>
#include <string>

namespace vision {

struct SeatInfo final {
  std::string  seat_id;
  std::uint8_t model{0};
  std::uint8_t drive_type{0};
  std::uint8_t side{0};
  std::uint8_t material{0};
};

} // namespace vision
