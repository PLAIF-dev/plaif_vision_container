find_package(JPEG REQUIRED)

if(NOT JPEG_FOUND)
  message(FATAL_ERROR "JPEG does not exist")
endif()

if(NOT TARGET JPEG::JPEG)
  message(FATAL_ERROR "JPEG package does not provide JPEG::JPEG")
endif()
