set(_vision_test_targets "")

add_executable(coordinator-contract-test
  p0-a/coordinator-contract-test.cpp
)
target_compile_options(coordinator-contract-test PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(coordinator-contract-test PRIVATE
  plaif::coordinator-core
  GTest::gtest_main
)
gtest_discover_tests(coordinator-contract-test PROPERTIES TIMEOUT 10)
list(APPEND _vision_test_targets coordinator-contract-test)

add_executable(frame-manager-v1-test
  p0-c/frame-manager-v1-test.cpp
)
target_compile_options(frame-manager-v1-test PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(frame-manager-v1-test PRIVATE
  plaif::coordinator-core
  GTest::gtest_main
)
gtest_discover_tests(frame-manager-v1-test PROPERTIES TIMEOUT 10)
list(APPEND _vision_test_targets frame-manager-v1-test)

if(PLAIF_VISION_BUILD_ROS2)
  add_executable(vision-container-process-test
    p0-a/vision-container-process-test.cpp
  )
  target_compile_options(vision-container-process-test PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_definitions(vision-container-process-test PRIVATE
    PLAIF_VISION_CONTAINER_BIN="$<TARGET_FILE:vision_container_node>"
    PLAIF_VISION_EXPECTED_CONFIG_DIR="${PLAIF_STEAM_CONFIG_DIR}"
    PLAIF_VISION_WITHOUT_CUDA=${_plaif_vision_without_cuda}
  )
  target_link_libraries(vision-container-process-test PRIVATE
    rclcpp::rclcpp
    rclcpp_action::rclcpp_action
    plaif_steam_msgs::plaif_steam_msgs
    GTest::gtest_main
  )
  add_dependencies(vision-container-process-test vision_container_node)
  gtest_discover_tests(vision-container-process-test PROPERTIES TIMEOUT 10)
  list(APPEND _vision_test_targets vision-container-process-test)

  add_executable(vision-endpoint-ros2-test
    p0-d/vision-endpoint-ros2-test.cpp
  )
  target_compile_options(vision-endpoint-ros2-test PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(vision-endpoint-ros2-test PRIVATE
    plaif::coordinator-ros2
    rclcpp_action::rclcpp_action
    plaif_steam_msgs::plaif_steam_msgs
    GTest::gtest_main
  )
  gtest_discover_tests(vision-endpoint-ros2-test PROPERTIES TIMEOUT 10)
  list(APPEND _vision_test_targets vision-endpoint-ros2-test)
endif()

set(PLAIF_VISION_TEST_TARGETS "${_vision_test_targets}" PARENT_SCOPE)
