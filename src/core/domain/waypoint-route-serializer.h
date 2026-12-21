#pragma once

#include <plaif_vision_container/interface/i-polishing.h>
#include <plaif_vision_container/vision-session.h>

#include <cstddef>
#include <string>
#include <vector>

namespace plaif_vision_container {

struct RouteValidationRes final {
  bool ok{false};
  bool size_exceeded{false};
  std::string detail;
};

struct RouteSerializationRes final {
  VisionAlarmCode err{VisionAlarmCode::kOk};
  std::vector<CellRoutePlan> routes;
  std::string detail;
};

auto ValidatePhaseJson(const std::string& route_json,
                       std::size_t max_route_bytes = kDefaultMaxRouteBytes) -> RouteValidationRes;

auto SerializeCellWaypointPlans(const SeatSpec& seat,
                                const std::vector<std::string>& cell_names,
                                const std::vector<CellWaypointPlan>& plans,
                                const char* mode_tag,
                                std::size_t max_route_bytes = kDefaultMaxRouteBytes) -> RouteSerializationRes;

}
