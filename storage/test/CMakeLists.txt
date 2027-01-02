if(NOT TARGET GTest::gtest_main)
  find_package(GTest REQUIRED)
endif()

if(NOT TARGET Threads::Threads)
  find_package(Threads REQUIRED)
endif()

include(GoogleTest)

add_executable(slot-store-test
  p0-a/slot-store-test.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/../src/domain/slot-store.cpp
)
target_compile_definitions(slot-store-test PRIVATE PLAIF_VISION_STORAGE_STATIC_DEFINE)
target_include_directories(slot-store-test PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/../include
  ${CMAKE_BINARY_DIR}/export
  ${CMAKE_CURRENT_SOURCE_DIR}/../src
)
target_link_libraries(slot-store-test PRIVATE
  GTest::gtest_main
  Threads::Threads
)
target_compile_options(slot-store-test PRIVATE -Wall -Wextra -Wpedantic)
gtest_discover_tests(slot-store-test PROPERTIES TIMEOUT 10)

set(_pvs_test_targets slot-store-test)

if(PLAIF_VISION_BUILD_ROS2)
  add_executable(multiprocess-helper
    p0-a/multiprocess-helper.cpp
  )
  target_link_libraries(multiprocess-helper PRIVATE
    plaif::vision-storage
    rclcpp::rclcpp
    Threads::Threads
  )
  target_compile_options(multiprocess-helper PRIVATE -Wall -Wextra -Wpedantic)

  add_executable(block-storage-test
    p0-a/block-storage-test.cpp
  )
  target_link_libraries(block-storage-test PRIVATE
    plaif::vision-storage
    rclcpp::rclcpp
    GTest::gtest_main
    Threads::Threads
  )
  target_compile_options(block-storage-test PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_definitions(block-storage-test PRIVATE
    "PLAIF_STORAGE_HELPER_BIN=\"$<TARGET_FILE:multiprocess-helper>\""
  )
  add_dependencies(block-storage-test multiprocess-helper)
  gtest_discover_tests(block-storage-test PROPERTIES TIMEOUT 20)

  list(APPEND _pvs_test_targets block-storage-test)
endif()

set(PLAIF_VISION_STORAGE_TEST_TARGETS "${_pvs_test_targets}" PARENT_SCOPE)
