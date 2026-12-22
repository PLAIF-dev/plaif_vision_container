add_vision_core_library(
  NAME polishing
  INCLUDE_DIR "${PROJECT_SOURCE_DIR}/node/polishing/core"
)

add_vision_ros2_library(
  NAME polishing
  INCLUDE_DIR "${PROJECT_SOURCE_DIR}/node/polishing/ros2"
)
