set(_coord_test_targets "")

add_executable(coordinator-contract-test
  p0-a/coordinator-contract-test.cpp
)
target_compile_options(coordinator-contract-test PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(coordinator-contract-test PRIVATE
  plaif::coordinator-core
  GTest::gtest_main
)
gtest_discover_tests(coordinator-contract-test PROPERTIES TIMEOUT 10)
list(APPEND _coord_test_targets coordinator-contract-test)

add_executable(frame-manager-v1-test
  p0-c/frame-manager-v1-test.cpp
)
target_compile_options(frame-manager-v1-test PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(frame-manager-v1-test PRIVATE
  plaif::coordinator-core
  GTest::gtest_main
)
gtest_discover_tests(frame-manager-v1-test PROPERTIES TIMEOUT 10)
list(APPEND _coord_test_targets frame-manager-v1-test)

add_executable(vision-controller-v1-test
  p0-b/vision-controller-v1-test.cpp
)
target_compile_options(vision-controller-v1-test PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(vision-controller-v1-test PRIVATE
  plaif::coordinator-core
  GTest::gtest_main
)
gtest_discover_tests(vision-controller-v1-test PROPERTIES TIMEOUT 10)
list(APPEND _coord_test_targets vision-controller-v1-test)

if(PLAIF_VISION_BUILD_ROS2)
  add_executable(coordinator-node-test
    p0-a/coordinator-node-test.cpp
  )
  target_compile_options(coordinator-node-test PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(coordinator-node-test PRIVATE
    plaif::coordinator-ros2
    rclcpp::rclcpp
    GTest::gtest_main
  )
  gtest_discover_tests(coordinator-node-test PROPERTIES TIMEOUT 10)
  list(APPEND _coord_test_targets coordinator-node-test)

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
  list(APPEND _coord_test_targets vision-endpoint-ros2-test)
endif()

set(PLAIF_VISION_COORDINATOR_TEST_TARGETS "${_coord_test_targets}" PARENT_SCOPE)
