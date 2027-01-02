cmake_minimum_required(VERSION 3.20)

project(plaif_vision_msgs VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(ament_cmake REQUIRED)
find_package(rosidl_default_generators REQUIRED)
find_package(plaif_steam_msgs 0.1.0 REQUIRED)

rosidl_generate_interfaces(${PROJECT_NAME}
  "msg/FrameHandle.msg"
  "srv/QueryPayloadSize.srv"
  "srv/RequestCapture.srv"
  "srv/RequestSegmentation.srv"
  "srv/RequestPolishing.srv"
  "srv/WriteBlock.srv"
  "srv/ReadBlock.srv"
  DEPENDENCIES plaif_steam_msgs
)

ament_export_dependencies(rosidl_default_runtime plaif_steam_msgs)
ament_package()
