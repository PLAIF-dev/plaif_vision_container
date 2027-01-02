set(_container_test_targets "")

add_executable(vision-container-process-test
  p0-a/vision-container-process-test.cpp
)
target_compile_options(vision-container-process-test PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(vision-container-process-test PRIVATE
  PLAIF_COMPONENT_CONTAINER_BIN="${RCLCPP_COMPONENT_CONTAINER_MT_BIN}"
  PLAIF_VISION_EXPECTED_CONFIG_DIR="${PLAIF_STEAM_CONFIG_DIR}"
  PLAIF_VISION_WITHOUT_CUDA=${_plaif_vision_without_cuda}
)
target_link_libraries(vision-container-process-test PRIVATE
  rclcpp::rclcpp
  rclcpp_action::rclcpp_action
  composition_interfaces::composition_interfaces
  plaif_steam_msgs::plaif_steam_msgs
  plaif_vision_msgs::plaif_vision_msgs
  GTest::gtest_main
)
gtest_discover_tests(vision-container-process-test PROPERTIES TIMEOUT 10)
list(APPEND _container_test_targets vision-container-process-test)

set(PLAIF_VISION_CONTAINER_TEST_TARGETS "${_container_test_targets}" PARENT_SCOPE)
