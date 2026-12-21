#include "domain/waypoint-route-serializer.h"

#include <array>
#include <cmath>
#include <exception>
#include <nlohmann/json.hpp>
#include <set>
#include <unordered_map>

namespace plaif_vision_container {

namespace {

inline constexpr std::array<const char*, 4> kPhaseColumnIds{
    "leftMove",
    "rightMove",
    "leftSteam",
    "rightSteam",
};

inline constexpr std::array<const char*, 4> kForbiddenFlowFields{
    "nextId",
    "nextPhaseConditions",
    "validation",
    "blockErrorPhase",
};

inline constexpr double kMmToM = 0.001;

auto HasReservedSeparator(const std::string& id) noexcept -> bool { return id.find("::") != std::string::npos; }

auto IsAllowedColumnId(const std::string& id) noexcept -> bool {
  for (const char* col : kPhaseColumnIds) {
    if (id == col) {
      return true;
    }
  }
  return false;
}

auto IsMoveColumn(const std::string& col_id) noexcept -> bool { return col_id == "leftMove" || col_id == "rightMove"; }

auto IsSteamColumn(const std::string& col_id) noexcept -> bool { return col_id == "leftSteam" || col_id == "rightSteam"; }

auto IsAllowedBlockTypeForColumn(const std::string& col_id,
                                 const std::string& type) noexcept -> bool {
  if (type == "syncWait") {
    return true;
  }
  if (type == "movePose") {
    return IsMoveColumn(col_id);
  }
  if (type == "dioWrite") {
    return IsSteamColumn(col_id);
  }
  return false;
}

auto HasForbiddenFlowField(const nlohmann::json& obj,
                           std::string& found_key) -> bool {
  for (const char* key : kForbiddenFlowFields) {
    if (obj.contains(key)) {
      found_key = key;
      return true;
    }
  }
  return false;
}

auto IsFiniteNumber(const nlohmann::json& value) noexcept -> bool {
  if (!value.is_number()) {
    return false;
  }
  return std::isfinite(value.get<double>());
}

auto ValidateBlock(const std::string& col_id,
                   const nlohmann::json& block,
                   std::set<std::string>& seen_block_ids,
                   std::unordered_map<std::string,
                                      std::set<std::string>>& sync_cols,
                   std::string& detail) -> bool {
  if (!block.is_object()) {
    detail = "block must be an object";
    return false;
  }
  std::string forbidden;
  if (HasForbiddenFlowField(block, forbidden)) {
    detail = "forbidden flow field in block: " + forbidden;
    return false;
  }
  if (!block.contains("id") || !block["id"].is_string()) {
    detail = "block missing string id";
    return false;
  }
  const std::string block_id = block["id"].get<std::string>();
  if (block_id.empty()) {
    detail = "block id must not be empty";
    return false;
  }
  if (HasReservedSeparator(block_id)) {
    detail = "block id contains reserved separator: " + block_id;
    return false;
  }
  if (!seen_block_ids.insert(block_id).second) {
    detail = "duplicate block id: " + block_id;
    return false;
  }
  if (!block.contains("type") || !block["type"].is_string()) {
    detail = "block missing string type: " + block_id;
    return false;
  }
  const std::string block_type = block["type"].get<std::string>();
  if (!IsAllowedBlockTypeForColumn(col_id, block_type)) {
    detail = "disallowed block type " + block_type + " in column " + col_id;
    return false;
  }
  if (block_type == "movePose") {
    if (!block.contains("poseMetersRad") || !block["poseMetersRad"].is_array() || block["poseMetersRad"].size() != 6U) {
      detail = "movePose missing 6-element poseMetersRad: " + block_id;
      return false;
    }
    for (const auto& elem : block["poseMetersRad"]) {
      if (!IsFiniteNumber(elem)) {
        detail = "movePose poseMetersRad contains non-finite value: " + block_id;
        return false;
      }
    }
    if (!block.contains("speedMps") || !IsFiniteNumber(block["speedMps"]) || block["speedMps"].get<double>() <= 0.0) {
      detail = "movePose requires positive finite speedMps: " + block_id;
      return false;
    }
    return true;
  }
  if (block_type == "dioWrite") {
    if (!block.contains("channel") || !block["channel"].is_string() || block["channel"].get<std::string>().empty()) {
      detail = "dioWrite requires non-empty string channel: " + block_id;
      return false;
    }
    if (!block.contains("value") || !block["value"].is_boolean()) {
      detail = "dioWrite requires boolean value: " + block_id;
      return false;
    }
    return true;
  }
  if (!block.contains("syncKey") || !block["syncKey"].is_string()) {
    detail = "syncWait requires string syncKey: " + block_id;
    return false;
  }
  const std::string sync_key = block["syncKey"].get<std::string>();
  if (sync_key.empty() || HasReservedSeparator(sync_key)) {
    detail = "syncWait has invalid syncKey: " + block_id;
    return false;
  }
  sync_cols[sync_key].insert(col_id);
  return true;
}

auto AppendArmWaypointBlocks(const PolishingWaypoint& wp,
                             const char* arm_prefix,
                             const char* mode_tag,
                             const SeatSpec& seat,
                             std::size_t seq,
                             bool& steam_active,
                             nlohmann::json& move_blocks,
                             nlohmann::json& steam_blocks) -> void {
  const std::string id_stem = std::string(arm_prefix) + "_" + std::to_string(seq) + "_" + std::to_string(wp.step_idx);
  const StudioPose studio = ToStudioPose(wp.tcp_pose);
  const double speed_mps = wp.speed_mm_s * kMmToM;

  if (wp.steam_on != steam_active) {
    const std::string sync_key = "sync_" + id_stem;
    move_blocks.push_back(nlohmann::json{
        {"id", std::string(arm_prefix) + "_msync_" + std::to_string(seq)},
        {"type", "syncWait"},
        {"syncKey", sync_key},
    });
    steam_blocks.push_back(nlohmann::json{
        {"id", std::string(arm_prefix) + "_ssync_" + std::to_string(seq)},
        {"type", "syncWait"},
        {"syncKey", sync_key},
    });
    steam_blocks.push_back(nlohmann::json{
        {"id", std::string(arm_prefix) + "_dio_" + std::to_string(seq)},
        {"type", "dioWrite"},
        {"channel", std::string(arm_prefix) + "Steam"},
        {"value", wp.steam_on},
    });
    steam_active = wp.steam_on;
  }

  move_blocks.push_back(nlohmann::json{
      {"id", std::string(arm_prefix) + "_mov_" + std::to_string(seq)},
      {"type", "movePose"},
      {"step", wp.step_idx},
      {"mode", mode_tag != nullptr ? mode_tag : "wrinkle_waypoints"},
      {"seatId", seat.seat_id},
      {"poseMetersRad", nlohmann::json::array({studio.x_m, studio.y_m, studio.z_m, studio.rx_rad, studio.ry_rad, studio.rz_rad})},
      {"speedMps", speed_mps},
  });
}

auto CloseSteamIfActive(const char* arm_prefix,
                        std::size_t seq,
                        bool& steam_active,
                        nlohmann::json& move_blocks,
                        nlohmann::json& steam_blocks) -> void {
  if (!steam_active) {
    return;
  }
  const std::string sync_key = "sync_" + std::string(arm_prefix) + "_end_" + std::to_string(seq);
  move_blocks.push_back(nlohmann::json{
      {"id", std::string(arm_prefix) + "_msync_end"},
      {"type", "syncWait"},
      {"syncKey", sync_key},
  });
  steam_blocks.push_back(nlohmann::json{
      {"id", std::string(arm_prefix) + "_ssync_end"},
      {"type", "syncWait"},
      {"syncKey", sync_key},
  });
  steam_blocks.push_back(nlohmann::json{
      {"id", std::string(arm_prefix) + "_dio_end"},
      {"type", "dioWrite"},
      {"channel", std::string(arm_prefix) + "Steam"},
      {"value", false},
  });
  steam_active = false;
}

auto BuildPhaseJsonString(const SeatSpec& seat,
                          const std::vector<PolishingWaypoint>& waypoints,
                          const char* mode_tag) -> std::string {
  nlohmann::json move_blocks_l = nlohmann::json::array();
  nlohmann::json move_blocks_r = nlohmann::json::array();
  nlohmann::json steam_blocks_l = nlohmann::json::array();
  nlohmann::json steam_blocks_r = nlohmann::json::array();

  bool steam_on_l = false;
  bool steam_on_r = false;
  std::size_t seq_l = 0U;
  std::size_t seq_r = 0U;

  for (const auto& wp : waypoints) {
    if (wp.arm == ArmId::kArmL) {
      AppendArmWaypointBlocks(wp, "l", mode_tag, seat, seq_l, steam_on_l, move_blocks_l, steam_blocks_l);
      ++seq_l;
    } else {
      AppendArmWaypointBlocks(wp, "r", mode_tag, seat, seq_r, steam_on_r, move_blocks_r, steam_blocks_r);
      ++seq_r;
    }
  }

  CloseSteamIfActive("l", seq_l, steam_on_l, move_blocks_l, steam_blocks_l);
  CloseSteamIfActive("r", seq_r, steam_on_r, move_blocks_r, steam_blocks_r);

  nlohmann::json phase{
      {"columns", nlohmann::json::array({
                      {{"id", "leftMove"}, {"blocks", std::move(move_blocks_l)}},
                      {{"id", "rightMove"}, {"blocks", std::move(move_blocks_r)}},
                      {{"id", "leftSteam"}, {"blocks", std::move(steam_blocks_l)}},
                      {{"id", "rightSteam"}, {"blocks", std::move(steam_blocks_r)}},
                  })},
  };
  return phase.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

}

auto ValidatePhaseJson(const std::string& route_json,
                       std::size_t max_route_bytes) -> RouteValidationRes {
  if (route_json.empty()) {
    return {false, false, "route_json is empty"};
  }
  if (max_route_bytes == 0U || route_json.size() > max_route_bytes) {
    return {false, true, "route_json exceeds max_route_bytes"};
  }

  nlohmann::json root;
  try {
    root = nlohmann::json::parse(route_json);
  } catch (const std::exception& err) {
    return {false, false, std::string("invalid json: ") + err.what()};
  }

  if (!root.is_object()) {
    return {false, false, "phase root must be a json object"};
  }

  std::string forbidden;
  if (HasForbiddenFlowField(root, forbidden)) {
    return {false, false, "forbidden flow field: " + forbidden};
  }

  if (!root.contains("columns") || !root["columns"].is_array()) {
    return {false, false, "phase missing columns array"};
  }
  if (root["columns"].size() != kPhaseColumnIds.size()) {
    return {false, false, "phase must contain exactly 4 columns"};
  }

  std::set<std::string> seen_columns;
  std::set<std::string> seen_blocks;
  std::unordered_map<std::string, std::set<std::string>> sync_cols;
  for (const auto& col : root["columns"]) {
    if (!col.is_object()) {
      return {false, false, "column entry must be an object"};
    }
    if (!col.contains("id") || !col["id"].is_string()) {
      return {false, false, "column missing string id"};
    }
    const std::string col_id = col["id"].get<std::string>();
    if (col_id.empty() || HasReservedSeparator(col_id) || !IsAllowedColumnId(col_id)) {
      return {false, false, "invalid column id: " + col_id};
    }
    if (!seen_columns.insert(col_id).second) {
      return {false, false, "duplicate column id: " + col_id};
    }
    if (!col.contains("blocks") || !col["blocks"].is_array()) {
      return {false, false, "column missing blocks array: " + col_id};
    }
    for (const auto& block : col["blocks"]) {
      std::string block_detail;
      if (!ValidateBlock(col_id, block, seen_blocks, sync_cols, block_detail)) {
        return {false, false, block_detail};
      }
    }
  }

  for (const auto& entry : sync_cols) {
    if (entry.second.size() < 2U) {
      return {false, false, "unpaired syncWait key: " + entry.first};
    }
  }

  return {true, false, ""};
}

auto SerializeCellWaypointPlans(const SeatSpec& seat,
                                const std::vector<std::string>& cell_names,
                                const std::vector<CellWaypointPlan>& plans,
                                const char* mode_tag,
                                std::size_t max_route_bytes) -> RouteSerializationRes {
  RouteSerializationRes res{};
  std::unordered_map<std::string, const std::vector<PolishingWaypoint>*> plan_by_cell;
  for (const auto& plan : plans) {
    if (!plan.cell.empty() && plan_by_cell.find(plan.cell) == plan_by_cell.end()) {
      plan_by_cell.emplace(plan.cell, &plan.waypoints);
    }
  }

  std::vector<std::string> ordered_cells;
  std::set<std::string> emitted;
  for (const auto& cell : cell_names) {
    if (!cell.empty() && emitted.insert(cell).second) {
      ordered_cells.push_back(cell);
    }
  }
  for (const auto& plan : plans) {
    if (!plan.cell.empty() && emitted.insert(plan.cell).second) {
      ordered_cells.push_back(plan.cell);
    }
  }

  static const std::vector<PolishingWaypoint> kEmptyWaypoints{};
  const std::string empty_phase_json = BuildPhaseJsonString(seat, kEmptyWaypoints, mode_tag);

  res.routes.reserve(ordered_cells.size());
  for (const auto& cell : ordered_cells) {
    const auto found = plan_by_cell.find(cell);
    const auto& waypoints = (found != plan_by_cell.end()) ? *found->second : kEmptyWaypoints;
    const std::string route_json = BuildPhaseJsonString(seat, waypoints, mode_tag);
    const auto validation = ValidatePhaseJson(route_json, max_route_bytes);
    if (!validation.ok) {
      if (res.err == VisionAlarmCode::kOk) {
        res.err = validation.size_exceeded ? VisionAlarmCode::kRouteSizeExceeded : VisionAlarmCode::kRouteValidationFailed;
        res.detail = cell + ": " + validation.detail;
      }
      res.routes.push_back(CellRoutePlan{cell, empty_phase_json});
      continue;
    }
    res.routes.push_back(CellRoutePlan{cell, route_json});
  }
  return res;
}

}
