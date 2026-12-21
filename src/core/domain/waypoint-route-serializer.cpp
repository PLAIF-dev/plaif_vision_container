#include "domain/waypoint-route-serializer.h"

#include <plaif_vision_container/route-schema.h>

#include <cmath>
#include <nlohmann/json.hpp>
#include <unordered_map>
#include <unordered_set>

namespace plaif_vision_container {

namespace {

inline constexpr double kMmToM = 0.001;
inline constexpr double kDegToRad = 3.14159265358979323846 / 180.0;

auto BuildPhaseJson(const SeatSpec& seat,
                    const std::string& cell,
                    const std::vector<PolishingWaypoint>& waypoints,
                    const char* mode_tag) -> std::string {
  nlohmann::ordered_json move_l = nlohmann::ordered_json::array();
  nlohmann::ordered_json move_r = nlohmann::ordered_json::array();
  nlohmann::ordered_json steam_l = nlohmann::ordered_json::array();
  nlohmann::ordered_json steam_r = nlohmann::ordered_json::array();

  bool steam_l_state = false;
  bool steam_r_state = false;
  std::uint32_t sync_l = 0U;
  std::uint32_t sync_r = 0U;

  for (const auto& wp : waypoints) {
    const bool is_arm_l = wp.arm == ArmId::kArmL;
    std::uint32_t& sync_id = is_arm_l ? sync_l : sync_r;
    bool& steam_state = is_arm_l ? steam_l_state : steam_r_state;
    nlohmann::ordered_json& move_col = is_arm_l ? move_l : move_r;
    nlohmann::ordered_json& steam_col = is_arm_l ? steam_l : steam_r;

    ++sync_id;
    const nlohmann::ordered_json pose = nlohmann::ordered_json::array({
        wp.tcp_pose.x_mm * kMmToM,
        wp.tcp_pose.y_mm * kMmToM,
        wp.tcp_pose.z_mm * kMmToM,
        wp.tcp_pose.rx_deg * kDegToRad,
        wp.tcp_pose.ry_deg * kDegToRad,
        wp.tcp_pose.rz_deg * kDegToRad,
    });
    move_col.push_back({
        {"step", wp.step_idx},
        {"pose", pose},
        {"speed_m_s", wp.speed_mm_s * kMmToM},
        {"sync", sync_id},
    });
    if (wp.steam_on != steam_state) {
      steam_col.push_back({
          {"syncWait", sync_id},
          {"steam", wp.steam_on},
      });
      steam_state = wp.steam_on;
    }
  }

  if (steam_l_state) {
    steam_l.push_back({
        {"syncWait", sync_l},
        {"steam", false},
    });
  }
  if (steam_r_state) {
    steam_r.push_back({
        {"syncWait", sync_r},
        {"steam", false},
    });
  }

  nlohmann::ordered_json doc = {
      {"schema_version", kWrinkleRouterSchemaVersion},
      {"seat_id", seat.seat_id},
      {"cell", cell},
      {"mode", mode_tag != nullptr ? mode_tag : "wrinkle_waypoints"},
      {"model", static_cast<unsigned int>(seat.model)},
      {"drive_type", static_cast<unsigned int>(seat.drive_type)},
      {"side", static_cast<unsigned int>(seat.side)},
      {"material", static_cast<unsigned int>(seat.material)},
      {"units", {{"linear", "m"}, {"angular", "rad"}}},
      {"leftMove", std::move(move_l)},
      {"rightMove", std::move(move_r)},
      {"leftSteam", std::move(steam_l)},
      {"rightSteam", std::move(steam_r)},
  };
  return doc.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

auto ValidateMoveArray(const nlohmann::json& arr,
                       const char* name,
                       std::unordered_set<std::uint64_t>& out_sync_ids) -> std::string {
  if (!arr.is_array()) {
    return std::string(name) + " must be an array";
  }
  bool has_prev_sync = false;
  std::uint64_t prev_sync = 0U;
  for (std::size_t i = 0; i < arr.size(); ++i) {
    const auto& item = arr[i];
    if (!item.is_object()) {
      return std::string(name) + " item must be an object";
    }
    if (!item.contains("step") || !item["step"].is_number_unsigned()) {
      return std::string(name) + " item missing unsigned step";
    }
    if (!item.contains("sync") || !item["sync"].is_number_unsigned()) {
      return std::string(name) + " item missing unsigned sync";
    }
    std::uint64_t sync_val = 0U;
    item["sync"].get_to(sync_val);
    if (has_prev_sync && sync_val <= prev_sync) {
      return std::string(name) + " sync values must strictly increase";
    }
    has_prev_sync = true;
    prev_sync = sync_val;
    out_sync_ids.insert(sync_val);
    double speed_m_s = -1.0;
    if (!item.contains("speed_m_s") || !item["speed_m_s"].is_number()) {
      return std::string(name) + " item invalid speed_m_s";
    }
    item["speed_m_s"].get_to(speed_m_s);
    if (!std::isfinite(speed_m_s) || speed_m_s < 0.0) {
      return std::string(name) + " item invalid speed_m_s";
    }
    if (!item.contains("pose") || !item["pose"].is_array() || item["pose"].size() != 6U) {
      return std::string(name) + " item pose must have 6 numeric elements";
    }
    for (const auto& val : item["pose"]) {
      if (!val.is_number()) {
        return std::string(name) + " item pose element must be finite number";
      }
      double num = 0.0;
      val.get_to(num);
      if (!std::isfinite(num)) {
        return std::string(name) + " item pose element must be finite number";
      }
    }
  }
  return {};
}

auto ValidateSteamArray(const nlohmann::json& arr,
                        const char* name,
                        const std::unordered_set<std::uint64_t>& valid_sync_ids) -> std::string {
  if (!arr.is_array()) {
    return std::string(name) + " must be an array";
  }
  bool steam_on = false;
  for (const auto& item : arr) {
    if (!item.is_object()) {
      return std::string(name) + " item must be an object";
    }
    if (!item.contains("syncWait") || !item["syncWait"].is_number_unsigned()) {
      return std::string(name) + " item missing unsigned syncWait";
    }
    if (!item.contains("steam") || !item["steam"].is_boolean()) {
      return std::string(name) + " item missing boolean steam";
    }
    std::uint64_t sync_wait = 0U;
    item["syncWait"].get_to(sync_wait);
    if (valid_sync_ids.find(sync_wait) == valid_sync_ids.end()) {
      return std::string(name) + " syncWait references missing move sync";
    }
    item["steam"].get_to(steam_on);
  }
  if (steam_on) {
    return std::string(name) + " must end with steam=false";
  }
  return {};
}

}

auto ValidateWrinkleRouteJson(const std::string& json_text) -> RouteValidationResult {
  RouteValidationResult res{};
  res.byte_size = json_text.size();
  if (json_text.empty()) {
    res.err_detail = "route json is empty";
    return res;
  }
  if (json_text.size() > kMaxRouteJsonBytes) {
    res.err_detail = "route json exceeds 4 MiB limit";
    return res;
  }
  nlohmann::json doc = nlohmann::json::parse(json_text, nullptr, false);
  if (doc.is_discarded() || !doc.is_object()) {
    res.err_detail = "invalid json syntax";
    return res;
  }
  std::string schema_version;
  if (!doc.contains("schema_version") || !doc["schema_version"].is_string()) {
    res.err_detail = "unsupported schema_version";
    return res;
  }
  doc["schema_version"].get_to(schema_version);
  if (schema_version != kWrinkleRouterSchemaVersion) {
    res.err_detail = "unsupported schema_version";
    return res;
  }
  if (!doc.contains("seat_id") || !doc["seat_id"].is_string()) {
    res.err_detail = "missing seat_id string";
    return res;
  }
  std::string cell_name;
  if (!doc.contains("cell") || !doc["cell"].is_string()) {
    res.err_detail = "missing non-empty cell string";
    return res;
  }
  doc["cell"].get_to(cell_name);
  if (cell_name.empty()) {
    res.err_detail = "missing non-empty cell string";
    return res;
  }
  if (!doc.contains("mode") || !doc["mode"].is_string()) {
    res.err_detail = "missing mode string";
    return res;
  }
  if (!doc.contains("units") || !doc["units"].is_object() || !doc["units"].contains("linear") || doc["units"]["linear"] != "m" || !doc["units"].contains("angular") ||
      doc["units"]["angular"] != "rad") {
    res.err_detail = "units must specify linear=m and angular=rad";
    return res;
  }

  for (const char* col_key : {"leftMove", "rightMove", "leftSteam", "rightSteam"}) {
    if (!doc.contains(col_key)) {
      res.err_detail = std::string("missing column ") + col_key;
      return res;
    }
  }

  std::unordered_set<std::uint64_t> sync_ids_l;
  std::unordered_set<std::uint64_t> sync_ids_r;
  std::string err = ValidateMoveArray(doc["leftMove"], "leftMove", sync_ids_l);
  if (!err.empty()) {
    res.err_detail = err;
    return res;
  }
  err = ValidateMoveArray(doc["rightMove"], "rightMove", sync_ids_r);
  if (!err.empty()) {
    res.err_detail = err;
    return res;
  }
  err = ValidateSteamArray(doc["leftSteam"], "leftSteam", sync_ids_l);
  if (!err.empty()) {
    res.err_detail = err;
    return res;
  }
  err = ValidateSteamArray(doc["rightSteam"], "rightSteam", sync_ids_r);
  if (!err.empty()) {
    res.err_detail = err;
    return res;
  }

  res.valid = true;
  return res;
}

auto BuildEmptyCellRoutes(const SeatSpec& seat,
                          const std::vector<std::string>& cell_names,
                          const char* mode_tag) -> std::vector<CellRoutePlan> {
  return SerializeCellWaypointPlans(seat, {}, cell_names, mode_tag);
}

auto SerializeCellWaypointPlans(const SeatSpec& seat,
                                const std::vector<CellWaypointPlan>& plans,
                                const std::vector<std::string>& required_cells,
                                const char* mode_tag) -> std::vector<CellRoutePlan> {
  std::unordered_map<std::string, const std::vector<PolishingWaypoint>*> plan_map;
  std::vector<std::string> ordered_cells;
  std::unordered_set<std::string> seen;

  for (const auto& cell : required_cells) {
    if (!cell.empty() && seen.insert(cell).second) {
      ordered_cells.push_back(cell);
    }
  }
  for (const auto& plan : plans) {
    if (plan.cell.empty()) {
      continue;
    }
    plan_map[plan.cell] = &plan.waypoints;
    if (seen.insert(plan.cell).second) {
      ordered_cells.push_back(plan.cell);
    }
  }

  const std::vector<PolishingWaypoint> empty_waypoints;
  std::vector<CellRoutePlan> routes;
  routes.reserve(ordered_cells.size());
  for (const auto& cell : ordered_cells) {
    const auto it = plan_map.find(cell);
    const auto& wps = it != plan_map.end() ? *(it->second) : empty_waypoints;
    routes.push_back(CellRoutePlan{cell, BuildPhaseJson(seat, cell, wps, mode_tag)});
  }
  return routes;
}

}
