## @file standalone.cmake
## @brief Build this example and its Tactik UI dependencies from the checkout.
set(TACTIK_EXAMPLE_TARGET "${PROJECT_NAME}")
set(TACTIK_EXAMPLE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
set(BUILD_TESTING OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../.." tactik EXCLUDE_FROM_ALL)
add_custom_target(application ALL DEPENDS "${TACTIK_EXAMPLE_TARGET}")
