#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "polishing-error.h"

namespace vision::polishing {

enum class ArmSide : std::uint8_t {
  kLeft  = 0,
  kRight = 1,
};

enum class PartRole : std::uint8_t {
  kLines  = 0,
  kTaught = 1,
  kFaces  = 2,
};

struct SeatSpec final {
  std::string  seat_id;
  std::uint8_t model{0};
  std::uint8_t drive_type{0};
  std::uint8_t side{0};
  std::uint8_t material{0};
};

struct MaskView final {
  const std::uint8_t* data{nullptr};
  std::uint32_t       width{0};
  std::uint32_t       height{0};
  std::uint32_t       stride_bytes{0};
  std::uint8_t        channels{1};
};

struct CellRoute final {
  std::string cell;
  std::string route_json;
};

struct PolishingRequest final {
  std::uint64_t goal_id{0};
  SeatSpec      seat{};
  MaskView      mask{};
  bool          side_only_fallback{false};
};

struct PolishingResponse final {
  PolishingStatus        status{};
  std::vector<CellRoute> routes;
};

} // namespace vision::polishing
