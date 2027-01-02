cmake_minimum_required(VERSION 3.20)

project(plaif_vision_segmentation VERSION 0.1.0 LANGUAGES CXX)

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

if(NOT WITHOUT_CUDA)
  find_package(plaif_cuda 0.4.0 CONFIG REQUIRED)
  if(NOT TARGET plaif::plaif-cuda)
    message(FATAL_ERROR "plaif_cuda package does not provide plaif::plaif-cuda")
  endif()
endif()

add_library(segmentation-core INTERFACE)
add_library(plaif::segmentation-core ALIAS segmentation-core)
target_include_directories(segmentation-core
  INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/core>
)

if(PLAIF_VISION_BUILD_ROS2)
  find_package(ament_cmake REQUIRED)
  find_package(rclcpp REQUIRED)
  find_package(rclcpp_components REQUIRED)
  find_package(spdlog 1.12.0 REQUIRED)
  find_package(plaif_logger 0.1.0 REQUIRED)
  if(NOT TARGET plaif_logger::plaif_logger)
    message(FATAL_ERROR "plaif_logger package does not provide plaif_logger::plaif_logger")
  endif()
  find_package(plaif_vision_msgs 0.1.0 REQUIRED)
  if(NOT TARGET plaif_vision_msgs::plaif_vision_msgs)
    message(FATAL_ERROR "plaif_vision_msgs package does not provide plaif_vision_msgs::plaif_vision_msgs")
  endif()
  find_package(plaif_vision_storage 0.1.0 CONFIG REQUIRED)
  if(NOT TARGET plaif::vision-storage)
    message(FATAL_ERROR "plaif_vision_storage package does not provide plaif::vision-storage")
  endif()

  add_library(segmentation-ros2 SHARED
    ros2/segmentation-endpoint/segmentation-endpoint-ros2.cpp
    ros2/segmentation-node/segmentation-node.cpp
  )
  add_library(plaif::segmentation-ros2 ALIAS segmentation-ros2)
  target_include_directories(segmentation-ros2
    PUBLIC
      $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/ros2>
  )
  target_compile_options(segmentation-ros2 PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(segmentation-ros2
    PUBLIC
      plaif::segmentation-core
      rclcpp::rclcpp
    PRIVATE
      plaif_logger::plaif_logger
      plaif_vision_msgs::plaif_vision_msgs
      plaif::vision-storage
      rclcpp_components::component
  )

  include(CheckCXXCompilerFlag)
  rclcpp_components_register_node(segmentation-ros2
    PLUGIN "vision::ros2::SegmentationNode"
    EXECUTABLE segmentation_node
    EXECUTOR MultiThreadedExecutor
    NO_UNDEFINED_SYMBOLS
  )

  install(TARGETS segmentation-ros2
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
  )

  ament_package()
endif()
