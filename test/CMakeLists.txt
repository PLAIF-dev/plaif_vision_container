add_executable(vision-session-test
  p0-a/vision-session-test.cpp
)
target_link_libraries(vision-session-test PRIVATE
  plaif::vision-container-core
  plaif_logger::plaif_logger
  GTest::gtest_main
)
target_compile_options(vision-session-test PRIVATE -Wall -Wextra -Wpedantic)
include(GoogleTest)
gtest_discover_tests(vision-session-test PROPERTIES TIMEOUT 10)

add_executable(request-route-action-test
  p0-a/request-route-action-test.cpp
)
target_link_libraries(request-route-action-test PRIVATE
  plaif::vision-container-ros2
  plaif_logger::plaif_logger
  GTest::gtest_main
)
target_compile_options(request-route-action-test PRIVATE -Wall -Wextra -Wpedantic)
set_target_properties(request-route-action-test PROPERTIES BUILD_RPATH "${PLAIF_STEAM_MSGS_LIB_DIR}")
target_link_options(request-route-action-test PRIVATE -Wl,--disable-new-dtags)
gtest_discover_tests(request-route-action-test PROPERTIES TIMEOUT 10)

add_executable(vision-components-test
  p1-a/vision-components-test.cpp
)
target_link_libraries(vision-components-test PRIVATE
  plaif::vision-container-core
  plaif_logger::plaif_logger
  nlohmann_json::nlohmann_json
  GTest::gtest_main
)
target_compile_options(vision-components-test PRIVATE -Wall -Wextra -Wpedantic)
gtest_discover_tests(vision-components-test PROPERTIES TIMEOUT 10)

add_executable(request-route-cancel-test
  p1-a/request-route-cancel-test.cpp
)
target_link_libraries(request-route-cancel-test PRIVATE
  plaif::vision-container-ros2
  plaif_logger::plaif_logger
  GTest::gtest_main
)
target_compile_options(request-route-cancel-test PRIVATE -Wall -Wextra -Wpedantic)
set_target_properties(request-route-cancel-test PROPERTIES BUILD_RPATH "${PLAIF_STEAM_MSGS_LIB_DIR}")
target_link_options(request-route-cancel-test PRIVATE -Wl,--disable-new-dtags)
gtest_discover_tests(request-route-cancel-test PROPERTIES TIMEOUT 10)

set(VISION_CONTAINER_TEST_BINARIES
  vision-session-test
  request-route-action-test
  vision-components-test
  request-route-cancel-test
  PARENT_SCOPE
)
