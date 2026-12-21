include(GenerateExportHeader)

set(CMAKE_LIB_TARGET_NAME "vision-container-core")
set(VISION_CONTAINER_EXPORT_DIR "${CMAKE_CURRENT_BINARY_DIR}/vision-container-export")

add_library(
  ${CMAKE_LIB_TARGET_NAME} SHARED
  src/core/domain/interface-anchors.cpp
  src/core/domain/alarm-code-map.cpp
  src/core/domain/waypoint-route-serializer.cpp
  src/core/domain/vision-session.cpp
  src/core/infra/steam-config-loader.cpp
  src/core/infra/logging-stub-polishing.cpp
  src/core/infra/logging-stub-artifact-writer.cpp
  src/core/infra/blind-spot-polishing.cpp
  src/core/infra/dynamic-wrinkle-polishing.cpp
  src/core/infra/disk-artifact-writer.cpp
  src/core/composition/site/steam-vision-composition.cpp
)

add_library(plaif::${CMAKE_LIB_TARGET_NAME} ALIAS ${CMAKE_LIB_TARGET_NAME})

generate_export_header(
  ${CMAKE_LIB_TARGET_NAME}
  BASE_NAME vision_container
  EXPORT_FILE_NAME ${VISION_CONTAINER_EXPORT_DIR}/plaif_vision_container/vision-container-export.h
)

target_include_directories(
  ${CMAKE_LIB_TARGET_NAME}
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${VISION_CONTAINER_EXPORT_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core
    ${OpenCV_INCLUDE_DIRS}
)

target_compile_options(${CMAKE_LIB_TARGET_NAME} PRIVATE -Wall -Wextra -Wpedantic)

target_link_libraries(
  ${CMAKE_LIB_TARGET_NAME}
  PUBLIC
    plaif::sw-zivid-camera
    plaif::sw-segmentation
    spdlog::spdlog
  PRIVATE
    plaif::sw-cuda
    plaif_logger::plaif_logger
    nlohmann_json::nlohmann_json
    ${OpenCV_LIBS}
    yaml-cpp::yaml-cpp
    Threads::Threads
)

set_target_properties(
  ${CMAKE_LIB_TARGET_NAME} PROPERTIES
  VERSION ${PROJECT_VERSION}
  SOVERSION ${PROJECT_VERSION_MAJOR}
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON
  INSTALL_RPATH_USE_LINK_PATH TRUE
)
