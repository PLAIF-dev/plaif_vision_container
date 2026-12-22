add_vision_core_library(
  NAME segmentation
  INCLUDE_DIR "${PROJECT_SOURCE_DIR}/node/segmentation/core"
)

add_vision_ros2_library(
  NAME segmentation
  INCLUDE_DIR "${PROJECT_SOURCE_DIR}/node/segmentation/ros2"
)
