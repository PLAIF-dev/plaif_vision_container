#pragma once

#include <plaif_vision_container/vision-container-export.h>
#include <plaif_vision_container/vision-session.h>

#include <cstdint>

namespace plaif_vision_container {

struct VisionAlarmMeta final {
  VisionAlarmCode code{VisionAlarmCode::kOk};
  std::uint8_t wire_code{0};
  std::uint16_t control_alarm_code{0};
  const char* control_alarm_key{"ok"};
  std::uint16_t detail_alarm_code{0};
  const char* detail_alarm_key{"ok"};
};

VISION_CONTAINER_EXPORT auto MapVisionAlarmCode(VisionAlarmCode code) noexcept -> VisionAlarmMeta;

VISION_CONTAINER_EXPORT auto MapVisionWireErrorCode(std::uint8_t wire_code) noexcept -> VisionAlarmMeta;

}
