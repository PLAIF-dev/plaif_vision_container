find_package(Threads REQUIRED)

if(NOT Threads_FOUND)
  message(FATAL_ERROR "Threads does not exist")
endif()

if(NOT TARGET Threads::Threads)
  message(FATAL_ERROR "Threads package does not provide Threads::Threads")
endif()
