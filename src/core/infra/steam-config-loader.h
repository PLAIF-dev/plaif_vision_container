#pragma once

#include <string>
#include <vector>

namespace plaif_vision_container {

auto ReadRobotCellNames(const std::string& config_dir,
                        const std::vector<std::string>& fallback_cells) -> std::vector<std::string>;

}
