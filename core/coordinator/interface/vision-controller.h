#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace vision {

enum class Stage : std::uint8_t {
  kCapture = 1,
  kSegmentation = 2,
  kPolishing = 3,
};

enum class ActionOutcome : std::uint8_t {
  kSucceeded = 0,
  kCanceled = 1,
  kAborted = 2,
};

struct SeatInfo final {
  std::string seat_id;
  std::uint8_t model{0};
  std::uint8_t drive_type{0};
  std::uint8_t side{0};
  std::uint8_t material{0};
};

struct CellRoute final {
  std::string cell;
  std::string route_json;
};

struct RouteResult final {
  ActionOutcome outcome{ActionOutcome::kSucceeded};
  std::uint8_t error_code{0};
  std::vector<CellRoute> routes;
};

using StageCallback = std::function<void(Stage)>;

class IVisionController {
 public:
  virtual ~IVisionController() = default;

  virtual auto CanAcceptGoal(const SeatInfo& seat) const -> bool = 0;
  virtual auto ExecuteGoal(const SeatInfo& seat,
                           StageCallback on_stage) -> RouteResult = 0;
  virtual auto CancelGoal() -> void = 0;
};

}
