add_library(vision-container-ros2 SHARED
  src/ros2/convert.cpp
  src/ros2/request-route-server.cpp
)
add_library(plaif::vision-container-ros2 ALIAS vision-container-ros2)

generate_export_header(
  vision-container-ros2
  BASE_NAME vision_container_ros2
  EXPORT_FILE_NAME ${VISION_CONTAINER_EXPORT_DIR}/plaif_vision_container/vision-container-ros2-export.h
)

target_include_directories(vision-container-ros2
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${VISION_CONTAINER_EXPORT_DIR}>
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ros2
)
target_compile_options(vision-container-ros2 PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(vision-container-ros2 PUBLIC
  plaif::vision-container-core
  rclcpp::rclcpp
  rclcpp_action::rclcpp_action
  ${plaif_steam_msgs_TARGETS}
)
target_link_libraries(vision-container-ros2 PRIVATE
  plaif_logger::plaif_logger
)
set_target_properties(vision-container-ros2 PROPERTIES
  VERSION ${PROJECT_VERSION}
  SOVERSION ${PROJECT_VERSION_MAJOR}
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON
  INSTALL_RPATH_USE_LINK_PATH TRUE
  BUILD_RPATH "${PLAIF_STEAM_MSGS_LIB_DIR}"
)

add_executable(plaif_vision_container_node
  src/ros2/vision-container-main.cpp
)
target_compile_options(plaif_vision_container_node PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(plaif_vision_container_node PRIVATE
  PLAIF_STEAM_CONFIG_DIR="${PLAIF_STEAM_CONFIG_DIR}"
)
target_link_libraries(plaif_vision_container_node PRIVATE
  plaif::vision-container-ros2
  plaif_logger::plaif_logger
)
set_target_properties(plaif_vision_container_node PROPERTIES INSTALL_RPATH_USE_LINK_PATH TRUE BUILD_RPATH "${PLAIF_STEAM_MSGS_LIB_DIR}")
target_link_options(plaif_vision_container_node PRIVATE -Wl,--disable-new-dtags)

install(TARGETS vision-container-core vision-container-ros2
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(TARGETS plaif_vision_container_node RUNTIME DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY launch DESTINATION share/${PROJECT_NAME})
