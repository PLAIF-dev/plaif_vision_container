#pragma once

#include <plaif_vision_container/vision-container-export.h>

#include <cstddef>
#include <ctime>
#include <filesystem>
#include <string>

namespace plaif_vision_container {

VISION_CONTAINER_EXPORT auto IsSafeSeatId(const std::string& seat_id) noexcept -> bool;

VISION_CONTAINER_EXPORT auto PruneExpiredOverlayJpegs(const std::filesystem::path& log_root,
                                                      std::time_t now_sec,
                                                      int retention_days) -> std::size_t;

}
