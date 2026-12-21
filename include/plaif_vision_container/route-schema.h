#pragma once

#include <plaif_vision_container/interface/i-polishing.h>
#include <plaif_vision_container/vision-container-export.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace plaif_vision_container {

inline constexpr std::size_t kMaxRouteJsonBytes = 4U * 1024U * 1024U;
inline constexpr const char* kWrinkleRouterSchemaVersion = "wrinkle_router.v1";

struct RouteValidationResult final {
  bool valid{false};
  std::size_t byte_size{0};
  std::string err_detail;
};

VISION_CONTAINER_EXPORT auto ValidateWrinkleRouteJson(const std::string& json_text) -> RouteValidationResult;

VISION_CONTAINER_EXPORT auto BuildEmptyCellRoutes(const SeatSpec& seat,
                                                  const std::vector<std::string>& cell_names,
                                                  const char* mode_tag) -> std::vector<CellRoutePlan>;

}
