#pragma once

#include <memory>
#include <string>

#include "polishing-error.h"
#include "seat-asset.h"

namespace vision::polishing {

struct SeatLoadResult final {
  PolishingStatus                          status{};
  std::shared_ptr<const SeatAssetSnapshot> snapshot;
};

class ISeatRepository {
 public:
  virtual ~ISeatRepository() = default;

  [[nodiscard]] virtual auto LoadSeat(const std::string& seat_type,
                                      const std::string& side) -> SeatLoadResult = 0;
};

} // namespace vision::polishing
