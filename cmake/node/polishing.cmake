add_vision_core_library(
  NAME polishing
  INCLUDE_DIR "${PROJECT_SOURCE_DIR}/node/polishing/core"
)

add_vision_component_library(
  NAME polishing
  INCLUDE_DIR "${PROJECT_SOURCE_DIR}/node/polishing/ros2"
  PLUGIN "plaif_vision_container::PolishingComponent"
)
