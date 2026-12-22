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
    if(_dep MATCHES "^(rclcpp|ament_|plaif_steam_msgs|rosidl_)")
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

  add_library(${_target} STATIC ${ARG_SOURCES})
  add_library(plaif::${_target} ALIAS ${_target})

  target_include_directories(${_target}
    PUBLIC
      $<BUILD_INTERFACE:${ARG_INCLUDE_DIR}>
  )
  target_compile_options(${_target} PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(${_target}
    PUBLIC
      ${ARG_PUBLIC_DEPS}
    PRIVATE
      ${ARG_PRIVATE_DEPS}
  )
  set_target_properties(${_target} PROPERTIES
    POSITION_INDEPENDENT_CODE ON
  )
endfunction()

function(add_vision_ros2_library)
  cmake_parse_arguments(ARG "" "NAME;INCLUDE_DIR" "SOURCES;PUBLIC_DEPS;PRIVATE_DEPS" ${ARGN})

  if(ARG_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "add_vision_ros2_library: unexpected arguments: ${ARG_UNPARSED_ARGUMENTS}")
  endif()
  if(NOT ARG_NAME)
    message(FATAL_ERROR "add_vision_ros2_library: NAME is required")
  endif()
  if(NOT ARG_INCLUDE_DIR)
    message(FATAL_ERROR "add_vision_ros2_library: INCLUDE_DIR is required")
  endif()

  if(NOT PLAIF_VISION_BUILD_ROS2)
    return()
  endif()

  set(_target "${ARG_NAME}-ros2")
  set(_core_target "plaif::${ARG_NAME}-core")

  if(NOT TARGET ${_core_target})
    message(FATAL_ERROR "add_vision_ros2_library: missing core target '${_core_target}' for '${_target}'")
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
        ${ARG_PUBLIC_DEPS}
        ${ARG_PRIVATE_DEPS}
    )
    return()
  endif()

  add_library(${_target} STATIC ${ARG_SOURCES})
  add_library(plaif::${_target} ALIAS ${_target})

  target_include_directories(${_target}
    PUBLIC
      $<BUILD_INTERFACE:${ARG_INCLUDE_DIR}>
  )
  target_compile_options(${_target} PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(${_target}
    PUBLIC
      ${_core_target}
      rclcpp::rclcpp
      ${ARG_PUBLIC_DEPS}
    PRIVATE
      ${ARG_PRIVATE_DEPS}
  )
  set_target_properties(${_target} PROPERTIES
    POSITION_INDEPENDENT_CODE ON
  )
endfunction()
