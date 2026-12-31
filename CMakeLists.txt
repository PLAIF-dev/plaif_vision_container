cmake_minimum_required(VERSION 3.20)

project(plaif_vision_container VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(NOT PLAIF_STEAM_CONFIG_DIR)
  get_filename_component(PLAIF_STEAM_CONFIG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../config" ABSOLUTE)
endif()

if(NOT PLAIF_STEAM_DATA_DIR)
  get_filename_component(PLAIF_STEAM_DATA_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../data" ABSOLUTE)
endif()

option(PLAIF_VISION_BUILD_ROS2 "Build ROS 2 container executable and ament package hooks" ON)
option(WITHOUT_CUDA "Build plaif_vision_container without CUDA / plaif_cuda dependency" OFF)

if(WITHOUT_CUDA)
  set(_plaif_vision_without_cuda 1)
else()
  set(_plaif_vision_without_cuda 0)
endif()

include(cmake/dependency.cmake)
include(cmake/threads.cmake)
include(cmake/spdlog.cmake)
include(cmake/plaif-logger.cmake)
include(cmake/yaml-cpp.cmake)
include(cmake/nlohmann-json.cmake)
if(NOT WITHOUT_CUDA)
  include(cmake/plaif-cuda.cmake)
endif()
if(PLAIF_VISION_BUILD_ROS2)
  include(cmake/plaif-steam-msgs.cmake)
endif()

include(CTest)
if(BUILD_TESTING)
  include(cmake/gtest.cmake)
  include(GoogleTest)
endif()

include(cmake/vision-container.cmake)
include(cmake/node/camera.cmake)
include(cmake/node/coordinator.cmake)
include(cmake/node/polishing.cmake)
include(cmake/node/segmentation.cmake)

if(PLAIF_VISION_BUILD_ROS2)
  add_executable(vision_container_node
    app/main.cpp
  )
  target_compile_options(vision_container_node PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_definitions(vision_container_node PRIVATE
    PLAIF_STEAM_CONFIG_DIR="${PLAIF_STEAM_CONFIG_DIR}"
    PLAIF_STEAM_DATA_DIR="${PLAIF_STEAM_DATA_DIR}"
    PLAIF_VISION_VERSION="${PROJECT_VERSION}"
    PLAIF_VISION_WITHOUT_CUDA=${_plaif_vision_without_cuda}
  )
  target_link_libraries(vision_container_node PRIVATE
    plaif::camera-ros2
    plaif::coordinator-ros2
    plaif::polishing-ros2
    plaif::segmentation-ros2
    plaif_logger::plaif_logger
    rclcpp::rclcpp
  )

  install(TARGETS vision_container_node
    RUNTIME DESTINATION lib/${PROJECT_NAME}
  )
  install(DIRECTORY launch DESTINATION share/${PROJECT_NAME})
endif()

if(BUILD_TESTING)
  add_subdirectory(test)
  if(PLAIF_VISION_TEST_TARGETS)
    add_custom_target(plaif_vision_container_run_tests ALL
      COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure --no-tests=error
      WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
      DEPENDS ${PLAIF_VISION_TEST_TARGETS}
      COMMENT "Running plaif_vision_container tests"
      VERBATIM
    )
  endif()
endif()

if(PLAIF_VISION_BUILD_ROS2)
  ament_package()
endif()

message("")
message("= CMAKE STATUS =============================================")
message("    Project                  : ${PROJECT_NAME} ${PROJECT_VERSION}")
message("    C++ standard             : ${CMAKE_CXX_STANDARD}")
message("    Build type               : ${CMAKE_BUILD_TYPE}")
message("    ROS 2 build              : ${PLAIF_VISION_BUILD_ROS2}")
message("    Build testing            : ${BUILD_TESTING}")
message("    Without CUDA             : ${WITHOUT_CUDA}")
message("    Config dir               : ${PLAIF_STEAM_CONFIG_DIR}")
message("    Data dir                 : ${PLAIF_STEAM_DATA_DIR}")
if(NOT WITHOUT_CUDA)
  message("    plaif_cuda               : ${plaif_cuda_VERSION}")
else()
  message("    plaif_cuda               : disabled (WITHOUT_CUDA=ON)")
endif()
message("    plaif_logger             : ${plaif_logger_VERSION}")
if(PLAIF_VISION_BUILD_ROS2)
  message("    plaif_steam_msgs         : ${plaif_steam_msgs_VERSION}")
endif()
message("    nlohmann_json            : ${nlohmann_json_VERSION}")
message("============================================================")
message("")
