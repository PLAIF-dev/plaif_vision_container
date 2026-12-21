find_package(PNG REQUIRED)

if(NOT PNG_FOUND)
  message(FATAL_ERROR "PNG does not exist")
endif()

if(NOT TARGET PNG::PNG)
  message(FATAL_ERROR "PNG package does not provide PNG::PNG")
endif()
