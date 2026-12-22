add_vision_core_library(
  NAME camera
  INCLUDE_DIR "${PROJECT_SOURCE_DIR}/node/camera/core"
)

add_vision_component_library(
  NAME camera
  INCLUDE_DIR "${PROJECT_SOURCE_DIR}/node/camera/ros2"
  PLUGIN "plaif_vision_container::CameraComponent"
)
