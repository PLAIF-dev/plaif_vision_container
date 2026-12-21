cmake_minimum_required(VERSION 3.24)

project(plaif_vision_container VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(NOT PLAIF_STEAM_CONFIG_DIR)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../config/common/cells.yaml")
    get_filename_component(PLAIF_STEAM_CONFIG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../config" ABSOLUTE)
  elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../pj_hyundai_steam/config/common/cells.yaml")
    get_filename_component(PLAIF_STEAM_CONFIG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../pj_hyundai_steam/config" ABSOLUTE)
  else()
    get_filename_component(PLAIF_STEAM_CONFIG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../config" ABSOLUTE)
  endif()
endif()

include(cmake/dependency.cmake)
include(cmake/threads.cmake)
include(cmake/spdlog.cmake)
include(cmake/plaif-logger.cmake)
include(cmake/yaml-cpp.cmake)
include(cmake/nlohmann-json.cmake)
include(cmake/jpeg.cmake)
include(cmake/png.cmake)
include(cmake/sw-cuda.cmake)
include(cmake/sw-zivid-camera.cmake)
include(cmake/sw-segmentation.cmake)
include(cmake/plaif-steam-msgs.cmake)

if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
  set(CMAKE_INSTALL_PREFIX "/opt/plaif" CACHE PATH "Install prefix (plaif deploy policy)" FORCE)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

include(cmake/vision-container-core.cmake)
include(cmake/vision-container-ros2.cmake)
include(cmake/gtest.cmake)
enable_testing()
add_subdirectory(test)

if(VISION_CONTAINER_TEST_BINARIES)
  add_custom_target(plaif_vision_container_run_tests ALL
    COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure --no-tests=error
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    DEPENDS vision-container-core vision-container-ros2 plaif_vision_container_node ${VISION_CONTAINER_TEST_BINARIES}
    COMMENT "Running plaif_vision_container tests"
    VERBATIM
  )
endif()

ament_package()

message("")
message("= CMAKE STATUS =============================================")
message("    Project         : ${PROJECT_NAME} ${PROJECT_VERSION}")
message("    C++ standard    : ${CMAKE_CXX_STANDARD}")
message("    Build type      : ${CMAKE_BUILD_TYPE}")
message("    Config dir      : ${PLAIF_STEAM_CONFIG_DIR}")
message("    sw_cuda         : ${sw_cuda_VERSION}")
message("    sw_zivid_camera : ${sw_zivid_camera_VERSION}")
message("    sw_segmentation : ${sw_segmentation_VERSION}")
message("    plaif_logger    : ${plaif_logger_VERSION}")
message("    plaif_steam_msgs: ${plaif_steam_msgs_VERSION}")
message("    nlohmann_json   : ${nlohmann_json_VERSION}")
message("    PNG             : ${PNG_VERSION_STRING}")
message("============================================================")
message("")
