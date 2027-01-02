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
  get_filename_component(PLAIF_STEAM_CONFIG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../config" ABSOLUTE)
endif()

if(NOT PLAIF_STEAM_DATA_DIR)
  get_filename_component(PLAIF_STEAM_DATA_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../data" ABSOLUTE)
endif()

option(PLAIF_VISION_BUILD_ROS2 "Build ROS 2 composition container package and ament hooks" ON)
option(WITHOUT_CUDA "Build without CUDA / plaif_cuda dependency" OFF)

if(WITHOUT_CUDA)
  set(_plaif_vision_without_cuda 1)
else()
  set(_plaif_vision_without_cuda 0)
endif()

if(NOT PLAIF_VISION_BUILD_ROS2)
  return()
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp_components REQUIRED)

install(DIRECTORY launch DESTINATION share/${PROJECT_NAME})

include(CTest)
if(BUILD_TESTING)
  find_package(GTest 1.14.0 REQUIRED)
  include(GoogleTest)
  find_package(rclcpp REQUIRED)
  find_package(rclcpp_action REQUIRED)
  find_package(composition_interfaces REQUIRED)
  find_package(plaif_steam_msgs 0.1.0 REQUIRED)
  find_package(plaif_vision_msgs 0.1.0 REQUIRED)
  if(NOT TARGET plaif_vision_msgs::plaif_vision_msgs)
    message(FATAL_ERROR "plaif_vision_msgs package does not provide plaif_vision_msgs::plaif_vision_msgs")
  endif()

  find_program(RCLCPP_COMPONENT_CONTAINER_MT_BIN
    NAMES component_container_mt
    PATHS
      "${rclcpp_components_DIR}/../../../lib/rclcpp_components"
      "/opt/ros/$ENV{ROS_DISTRO}/lib/rclcpp_components"
    NO_DEFAULT_PATH
    REQUIRED
  )

  add_subdirectory(test)
  if(PLAIF_VISION_CONTAINER_TEST_TARGETS)
    add_custom_target(plaif_vision_container_run_tests ALL
      COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure --no-tests=error
      WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
      DEPENDS ${PLAIF_VISION_CONTAINER_TEST_TARGETS}
      COMMENT "Running plaif_vision_container tests"
      VERBATIM
    )
  endif()
endif()

ament_package()
