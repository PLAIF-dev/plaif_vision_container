#pragma once

#include <plaif_vision_container/interface/i-polishing.h>

#include <string>
#include <vector>

namespace plaif_vision_container {

auto SerializeCellWaypointPlans(const SeatSpec& seat,
                                const std::vector<CellWaypointPlan>& plans,
                                const std::vector<std::string>& required_cells,
                                const char* mode_tag) -> std::vector<CellRoutePlan>;

}
