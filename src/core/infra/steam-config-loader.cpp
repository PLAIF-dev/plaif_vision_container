#include "infra/steam-config-loader.h"

#include <plaif_logger/logger.h>
#include <yaml-cpp/yaml.h>

#include <exception>
#include <filesystem>

namespace plaif_vision_container {

auto ReadRobotCellNames(const std::string& config_dir,
                        const std::vector<std::string>& fallback_cells) -> std::vector<std::string> {
  if (config_dir.empty()) {
    LogWarning("config_dir empty; using fallback robot cells count={}", fallback_cells.size());
    return fallback_cells;
  }
  const std::filesystem::path cells_path = std::filesystem::path(config_dir) / "common" / "cells.yaml";
  std::error_code ec;
  if (!std::filesystem::exists(cells_path, ec)) {
    LogWarning("cells.yaml missing at {}; using fallback robot cells count={}", cells_path.string(), fallback_cells.size());
    return fallback_cells;
  }

  try {
    const YAML::Node root = YAML::LoadFile(cells_path.string());
    const YAML::Node cells = root["cells"];
    if (!cells || !cells.IsMap()) {
      LogWarning("cells.yaml invalid format at {}; using fallback robot cells", cells_path.string());
      return fallback_cells;
    }
    std::vector<std::string> robot_cells;
    for (const auto& entry : cells) {
      const std::string cell_name = entry.first.as<std::string>("");
      const YAML::Node kind_node = entry.second["kind"];
      const std::string kind = kind_node ? kind_node.as<std::string>("") : "";
      if (!cell_name.empty() && kind == "robot") {
        robot_cells.push_back(cell_name);
      }
    }
    if (robot_cells.empty()) {
      LogWarning("cells.yaml has zero robot cells at {}; using fallback", cells_path.string());
      return fallback_cells;
    }
    std::string joined;
    for (std::size_t i = 0; i < robot_cells.size(); ++i) {
      if (i > 0U) {
        joined += ",";
      }
      joined += robot_cells[i];
    }
    LogInfo("loaded robot cells from {} -> [{}]", cells_path.string(), joined);
    return robot_cells;
  } catch (const std::exception& err) {
    LogWarning("failed reading {}: {}; using fallback robot cells", cells_path.string(), err.what());
    return fallback_cells;
  }
}

}
