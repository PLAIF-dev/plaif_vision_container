cmake_minimum_required(VERSION 3.20)
project(plaif_vision_storage VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(PLAIF_VISION_BUILD_ROS2 "Build ROS 2 storage library and ament hooks" ON)

find_package(Threads REQUIRED)

if(PLAIF_VISION_BUILD_ROS2)
  find_package(ament_cmake REQUIRED)
  find_package(rclcpp REQUIRED)
  find_package(plaif_vision_msgs 0.1.0 REQUIRED)
  if(NOT TARGET plaif_vision_msgs::plaif_vision_msgs)
    message(FATAL_ERROR "plaif_vision_msgs package does not provide plaif_vision_msgs::plaif_vision_msgs")
  endif()

  include(GenerateExportHeader)

  add_library(vision-storage SHARED
    src/domain/slot-store.cpp
    src/infra/storage/block-storage.cpp
    src/infra/storage/block-accessor.cpp
    src/infra/storage/block-storage-factory.cpp
  )
  add_library(plaif::vision-storage ALIAS vision-storage)

  generate_export_header(vision-storage
    BASE_NAME plaif_vision_storage
    EXPORT_FILE_NAME "${CMAKE_CURRENT_BINARY_DIR}/export/plaif_vision_storage/plaif-vision-storage-export.h"
  )

  set_target_properties(vision-storage PROPERTIES
    OUTPUT_NAME plaif-vision-storage
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
  )

  target_include_directories(vision-storage
    PUBLIC
      $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
      $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/export>
      $<INSTALL_INTERFACE:include>
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/src
  )

  target_compile_options(vision-storage PRIVATE -Wall -Wextra -Wpedantic)
  target_link_options(vision-storage PRIVATE -Wl,--no-undefined)
  target_link_libraries(vision-storage PRIVATE
    Threads::Threads
    rclcpp::rclcpp
    plaif_vision_msgs::plaif_vision_msgs
  )

  install(TARGETS vision-storage
    EXPORT export_plaif_vision_storage
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
  )
  install(DIRECTORY include/
    DESTINATION include
  )
  install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/export/plaif_vision_storage/plaif-vision-storage-export.h"
    DESTINATION include/plaif_vision_storage
  )

  ament_export_targets(export_plaif_vision_storage NAMESPACE plaif::)
  ament_export_dependencies(rclcpp plaif_vision_msgs)
else()
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/export/plaif_vision_storage/plaif-vision-storage-export.h"
    "#pragma once\n"
    "#define PLAIF_VISION_STORAGE_EXPORT\n"
    "#define PLAIF_VISION_STORAGE_NO_EXPORT\n"
  )

  add_library(vision-storage INTERFACE)
  add_library(plaif::vision-storage ALIAS vision-storage)

  target_include_directories(vision-storage
    INTERFACE
      $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
      $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/export>
      $<INSTALL_INTERFACE:include>
  )

  include(CMakePackageConfigHelpers)
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/plaif_vision_storageConfig.cmake"
    "include(\"\${CMAKE_CURRENT_LIST_DIR}/export_plaif_vision_storage.cmake\")\n"
  )
  write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/plaif_vision_storageConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
  )

  install(TARGETS vision-storage
    EXPORT export_plaif_vision_storage
  )
  install(EXPORT export_plaif_vision_storage
    NAMESPACE plaif::
    DESTINATION lib/cmake/plaif_vision_storage
  )
  install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/plaif_vision_storageConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/plaif_vision_storageConfigVersion.cmake"
    DESTINATION lib/cmake/plaif_vision_storage
  )
  install(DIRECTORY include/plaif_vision_storage/interface
    DESTINATION include/plaif_vision_storage
  )
  install(FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/include/plaif_vision_storage/storage-config.h"
    "${CMAKE_CURRENT_BINARY_DIR}/export/plaif_vision_storage/plaif-vision-storage-export.h"
    DESTINATION include/plaif_vision_storage
  )
endif()

include(CTest)
if(BUILD_TESTING)
  find_package(GTest 1.14.0 REQUIRED)
  include(GoogleTest)
  add_subdirectory(test)
  if(PLAIF_VISION_STORAGE_TEST_TARGETS)
    add_custom_target(plaif_vision_storage_run_tests ALL
      COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure --no-tests=error
      WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
      DEPENDS ${PLAIF_VISION_STORAGE_TEST_TARGETS}
      COMMENT "Running plaif_vision_storage tests"
      VERBATIM
    )
  endif()
endif()

if(PLAIF_VISION_BUILD_ROS2)
  ament_package()
endif()
