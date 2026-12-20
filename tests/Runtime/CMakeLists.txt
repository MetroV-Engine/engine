# Tests of the runtime's own code (apps/runtime: its command line).
file(GLOB_RECURSE RUNTIME_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
add_executable(tests_runtime ${RUNTIME_TEST_SOURCES})
target_link_libraries(tests_runtime PRIVATE runtime_host Boost::ut)
add_test(NAME tests_runtime COMMAND tests_runtime)
