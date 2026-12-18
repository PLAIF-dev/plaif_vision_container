#include "domain/waypoint-route-serializer.h"

#include <sstream>

namespace plaif_vision_container {

auto SerializeCellWaypointPlans(const SeatSpec& seat,
                                const std::vector<CellWaypointPlan>& plans,
                                const char* mode_tag) -> std::vector<CellRoutePlan> {
  std::vector<CellRoutePlan> routes;
  routes.reserve(plans.size());
  for (const auto& plan : plans) {
    if (plan.cell.empty() || plan.waypoints.empty()) {
      continue;
    }
    std::ostringstream oss;
    oss << "{\"seat_id\":\"" << seat.seat_id << "\",\"cell\":\"" << plan.cell << "\",\"mode\":\"" << mode_tag
        << "\",\"model\":" << static_cast<unsigned int>(seat.model) << ",\"drive_type\":" << static_cast<unsigned int>(seat.drive_type)
        << ",\"side\":" << static_cast<unsigned int>(seat.side) << ",\"material\":" << static_cast<unsigned int>(seat.material) << ",\"waypoints\":[";
    for (std::size_t i = 0; i < plan.waypoints.size(); ++i) {
      const auto& wp = plan.waypoints[i];
      if (i > 0U) {
        oss << ",";
      }
      oss << "{\"step\":" << wp.step_idx << ",\"arm\":\"" << (wp.arm == ArmId::kArmL ? "L" : "R") << "\",\"pose\":["
          << wp.tcp_pose.x_mm << "," << wp.tcp_pose.y_mm << "," << wp.tcp_pose.z_mm << ","
          << wp.tcp_pose.rx_deg << "," << wp.tcp_pose.ry_deg << "," << wp.tcp_pose.rz_deg << "]"
          << ",\"speed_mm_s\":" << wp.speed_mm_s << ",\"steam\":" << (wp.steam_on ? "true" : "false") << "}";
    }
    oss << "]}";
    routes.push_back(CellRoutePlan{plan.cell, oss.str()});
  }
  return routes;
}

}
