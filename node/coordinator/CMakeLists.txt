cmake_minimum_required(VERSION 3.20)

project(plaif_vision_coordinator VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(NOT PLAIF_STEAM_CONFIG_DIR)
  get_filename_component(PLAIF_STEAM_CONFIG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../config" ABSOLUTE)
endif()

if(NOT PLAIF_STEAM_DATA_DIR)
  get_filename_component(PLAIF_STEAM_DATA_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../data" ABSOLUTE)
endif()

option(PLAIF_VISION_BUILD_ROS2 "Build ROS 2 composable node and ament package hooks" ON)
option(WITHOUT_CUDA "Build without CUDA / plaif_cuda dependency" OFF)

if(WITHOUT_CUDA)
  set(_plaif_vision_without_cuda 1)
else()
  set(_plaif_vision_without_cuda 0)
endif()

find_package(Threads REQUIRED)
find_package(spdlog 1.12.0 REQUIRED)
find_package(plaif_logger 0.1.0 REQUIRED)
if(NOT TARGET plaif_logger::plaif_logger)
  message(FATAL_ERROR "plaif_logger package does not provide plaif_logger::plaif_logger")
endif()
find_package(plaif_vision_storage 0.1.0 CONFIG REQUIRED)
if(NOT TARGET plaif::vision-storage)
  message(FATAL_ERROR "plaif_vision_storage package does not provide plaif::vision-storage")
endif()

add_library(coordinator-core STATIC
  core/frame-manager/frame-manager-v1.cpp
  core/vision-controller/vision-controller-v1.cpp
)
add_library(plaif::coordinator-core ALIAS coordinator-core)
target_include_directories(coordinator-core
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/core>
)
target_compile_options(coordinator-core PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(coordinator-core
  PUBLIC
    plaif::vision-storage
  PRIVATE
    plaif_logger::plaif_logger
)
set_target_properties(coordinator-core PROPERTIES
  POSITION_INDEPENDENT_CODE ON
)

if(PLAIF_VISION_BUILD_ROS2)
  find_package(ament_cmake REQUIRED)
  find_package(rclcpp REQUIRED)
  find_package(rclcpp_action REQUIRED)
  find_package(rclcpp_components REQUIRED)
  find_package(plaif_steam_msgs 0.1.0 REQUIRED)
  if(NOT TARGET plaif_steam_msgs::plaif_steam_msgs)
    message(FATAL_ERROR "plaif_steam_msgs package does not provide plaif_steam_msgs::plaif_steam_msgs")
  endif()
  find_package(plaif_vision_msgs 0.1.0 REQUIRED)
  if(NOT TARGET plaif_vision_msgs::plaif_vision_msgs)
    message(FATAL_ERROR "plaif_vision_msgs package does not provide plaif_vision_msgs::plaif_vision_msgs")
  endif()

  add_library(coordinator-ros2 SHARED
    ros2/client/camera-client-ros2.cpp
    ros2/client/segmentation-client-ros2.cpp
    ros2/client/polishing-client-ros2.cpp
    ros2/vision-endpoint/vision-endpoint-ros2.cpp
    ros2/coordinator-node/coordinator-node.cpp
  )
  add_library(plaif::coordinator-ros2 ALIAS coordinator-ros2)
  target_include_directories(coordinator-ros2
    PUBLIC
      $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/ros2>
  )
  target_compile_options(coordinator-ros2 PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_definitions(coordinator-ros2 PRIVATE
    PLAIF_STEAM_CONFIG_DIR="${PLAIF_STEAM_CONFIG_DIR}"
    PLAIF_STEAM_DATA_DIR="${PLAIF_STEAM_DATA_DIR}"
    PLAIF_VISION_VERSION="${PROJECT_VERSION}"
    PLAIF_VISION_WITHOUT_CUDA=${_plaif_vision_without_cuda}
  )
  target_link_libraries(coordinator-ros2
    PUBLIC
      plaif::coordinator-core
      rclcpp::rclcpp
    PRIVATE
      plaif_logger::plaif_logger
      rclcpp_action::rclcpp_action
      rclcpp_components::component
      plaif_steam_msgs::plaif_steam_msgs
      plaif_vision_msgs::plaif_vision_msgs
  )

  include(CheckCXXCompilerFlag)
  rclcpp_components_register_node(coordinator-ros2
    PLUGIN "vision::ros2::CoordinatorNode"
    EXECUTABLE coordinator_node
    EXECUTOR MultiThreadedExecutor
    NO_UNDEFINED_SYMBOLS
  )

  install(TARGETS coordinator-ros2
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
  )

  add_library(coordinator-headers OBJECT EXCLUDE_FROM_ALL test/coordinator-headers.cpp)
  target_link_libraries(coordinator-headers PRIVATE plaif::coordinator-ros2)
endif()

include(CTest)
if(BUILD_TESTING)
  find_package(GTest 1.14.0 REQUIRED)
  include(GoogleTest)
  add_subdirectory(test)
  if(PLAIF_VISION_COORDINATOR_TEST_TARGETS)
    add_custom_target(plaif_vision_coordinator_run_tests ALL
      COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure --no-tests=error
      WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
      DEPENDS ${PLAIF_VISION_COORDINATOR_TEST_TARGETS}
      COMMENT "Running plaif_vision_coordinator tests"
      VERBATIM
    )
  endif()
endif()

if(PLAIF_VISION_BUILD_ROS2)
  ament_package()
endif()
