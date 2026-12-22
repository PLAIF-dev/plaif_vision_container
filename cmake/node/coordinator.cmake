add_vision_core_library(
  NAME coordinator
  INCLUDE_DIR "${PROJECT_SOURCE_DIR}/node/coordinator/core"
)

add_vision_component_library(
  NAME coordinator
  INCLUDE_DIR "${PROJECT_SOURCE_DIR}/node/coordinator/ros2"
  PLUGIN "plaif_vision_container::CoordinatorComponent"
  PRIVATE_DEPS
    rclcpp_action::rclcpp_action
    plaif_steam_msgs::plaif_steam_msgs
)

# Provide a compile command for clangd while coordinator is header-only.
if(PLAIF_VISION_BUILD_ROS2)
  add_library(coordinator-headers OBJECT EXCLUDE_FROM_ALL test/coordinator-headers.cpp)
  target_link_libraries(coordinator-headers PRIVATE plaif::coordinator-ros2)
endif()
