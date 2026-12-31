add_vision_core_library(
  NAME coordinator
  INCLUDE_DIR "${PROJECT_SOURCE_DIR}/node/coordinator/core"
  SOURCES
    "${PROJECT_SOURCE_DIR}/node/coordinator/core/frame-manager/frame-manager-v1.cpp"
    "${PROJECT_SOURCE_DIR}/node/coordinator/core/vision-controller/vision-controller-v1.cpp"
  PRIVATE_DEPS
    plaif_logger::plaif_logger
)

add_vision_ros2_library(
  NAME coordinator
  INCLUDE_DIR "${PROJECT_SOURCE_DIR}/node/coordinator/ros2"
  SOURCES
    "${PROJECT_SOURCE_DIR}/node/coordinator/ros2/vision-endpoint/vision-endpoint-ros2.cpp"
  PRIVATE_DEPS
    plaif_logger::plaif_logger
    rclcpp_action::rclcpp_action
    plaif_steam_msgs::plaif_steam_msgs
)

# Provide a compile command for clangd for coordinator-ros2 header-only client interfaces.
if(PLAIF_VISION_BUILD_ROS2)
  add_library(coordinator-headers OBJECT EXCLUDE_FROM_ALL test/coordinator-headers.cpp)
  target_link_libraries(coordinator-headers PRIVATE plaif::coordinator-ros2)
endif()
