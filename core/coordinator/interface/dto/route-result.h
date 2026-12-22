#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace vision {

enum class ActionResult : std::uint8_t {
  kSucceeded = 0,
  kCanceled = 1,
  kAborted = 2,
};

struct CellRoute final {
  std::string cell;
  std::string route_json;
};

struct RouteResult final {
  ActionResult outcome{ActionResult::kSucceeded};
  std::uint8_t error_code{0};
  std::vector<CellRoute> routes;
};

} // namespace vision
