include(GenerateExportHeader)

function(add_vision_core_library)
  cmake_parse_arguments(ARG "" "NAME;INCLUDE_DIR" "SOURCES;PUBLIC_DEPS;PRIVATE_DEPS" ${ARGN})

  if(ARG_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "add_vision_core_library: unexpected arguments: ${ARG_UNPARSED_ARGUMENTS}")
  endif()
  if(NOT ARG_NAME)
    message(FATAL_ERROR "add_vision_core_library: NAME is required")
  endif()
  if(NOT ARG_INCLUDE_DIR)
    message(FATAL_ERROR "add_vision_core_library: INCLUDE_DIR is required")
  endif()

  set(_target "${ARG_NAME}-core")

  foreach(_dep IN LISTS ARG_PUBLIC_DEPS ARG_PRIVATE_DEPS)
    if(_dep MATCHES "^(rclcpp|ament_|plaif_steam_msgs)")
      message(FATAL_ERROR "Core library '${_target}' must not link ROS 2 target '${_dep}'")
    endif()
  endforeach()

  if(NOT ARG_SOURCES)
    add_library(${_target} INTERFACE)
    add_library(plaif::${_target} ALIAS ${_target})
    target_include_directories(${_target}
      INTERFACE
        $<BUILD_INTERFACE:${ARG_INCLUDE_DIR}>
    )
    if(ARG_PUBLIC_DEPS OR ARG_PRIVATE_DEPS)
      target_link_libraries(${_target}
        INTERFACE
          ${ARG_PUBLIC_DEPS}
          ${ARG_PRIVATE_DEPS}
      )
    endif()
    return()
  endif()

  string(REPLACE "-" "_" _export_base "${_target}")
  set(_export_dir "${CMAKE_CURRENT_BINARY_DIR}/export/${_target}")

  add_library(${_target} SHARED ${ARG_SOURCES})
  add_library(plaif::${_target} ALIAS ${_target})

  generate_export_header(
    ${_target}
    BASE_NAME ${_export_base}
    EXPORT_FILE_NAME "${_export_dir}/${_target}-export.h"
  )

  target_include_directories(${_target}
    PUBLIC
      $<BUILD_INTERFACE:${ARG_INCLUDE_DIR}>
      $<BUILD_INTERFACE:${_export_dir}>
  )
  target_compile_options(${_target} PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_definitions(${_target} PRIVATE
    PLAIF_STEAM_CONFIG_DIR="${PLAIF_STEAM_CONFIG_DIR}"
  )
  target_link_libraries(${_target}
    PUBLIC
      ${ARG_PUBLIC_DEPS}
    PRIVATE
      ${ARG_PRIVATE_DEPS}
  )
  set_target_properties(${_target} PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
    INSTALL_RPATH "$ORIGIN"
    INSTALL_RPATH_USE_LINK_PATH FALSE
  )
  install(TARGETS ${_target}
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
    RUNTIME DESTINATION bin
  )
endfunction()

function(add_vision_component_library)
  cmake_parse_arguments(ARG "" "NAME;PLUGIN;INCLUDE_DIR" "SOURCES;PUBLIC_DEPS;PRIVATE_DEPS" ${ARGN})

  if(ARG_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "add_vision_component_library: unexpected arguments: ${ARG_UNPARSED_ARGUMENTS}")
  endif()
  if(NOT ARG_NAME)
    message(FATAL_ERROR "add_vision_component_library: NAME is required")
  endif()
  if(NOT ARG_INCLUDE_DIR)
    message(FATAL_ERROR "add_vision_component_library: INCLUDE_DIR is required")
  endif()
  if(NOT ARG_PLUGIN)
    message(FATAL_ERROR "add_vision_component_library: PLUGIN is required")
  endif()

  if(NOT PLAIF_VISION_BUILD_ROS2)
    return()
  endif()

  set(_target "${ARG_NAME}-ros2")
  set(_core_target "plaif::${ARG_NAME}-core")

  if(NOT TARGET ${_core_target})
    message(FATAL_ERROR "add_vision_component_library: missing core target '${_core_target}' for '${_target}'")
  endif()

  if(NOT ARG_SOURCES)
    add_library(${_target} INTERFACE)
    add_library(plaif::${_target} ALIAS ${_target})
    target_include_directories(${_target}
      INTERFACE
        $<BUILD_INTERFACE:${ARG_INCLUDE_DIR}>
    )
    target_link_libraries(${_target}
      INTERFACE
        ${_core_target}
        rclcpp::rclcpp
        rclcpp_components::component
        ${ARG_PUBLIC_DEPS}
        ${ARG_PRIVATE_DEPS}
    )
    return()
  endif()

  add_library(${_target} SHARED ${ARG_SOURCES})
  add_library(plaif::${_target} ALIAS ${_target})

  target_include_directories(${_target}
    PRIVATE
      ${ARG_INCLUDE_DIR}
  )
  target_compile_options(${_target} PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_definitions(${_target} PRIVATE
    PLAIF_STEAM_CONFIG_DIR="${PLAIF_STEAM_CONFIG_DIR}"
  )
  target_link_libraries(${_target}
    PUBLIC
      ${ARG_PUBLIC_DEPS}
    PRIVATE
      ${_core_target}
      rclcpp::rclcpp
      rclcpp_components::component
      ${ARG_PRIVATE_DEPS}
  )
  set_target_properties(${_target} PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    INSTALL_RPATH "$ORIGIN"
    INSTALL_RPATH_USE_LINK_PATH FALSE
  )
  rclcpp_components_register_nodes(${_target} "${ARG_PLUGIN}")
  install(TARGETS ${_target}
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
    RUNTIME DESTINATION bin
  )
endfunction()
