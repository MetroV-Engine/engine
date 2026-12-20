# Tests of the runtime's host code (apps/runtime: its command line and its
# SDL window). Headless: SDL's dummy video driver, no display needed.
file(GLOB_RECURSE RUNTIME_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
find_package(SDL3 CONFIG REQUIRED)
add_executable(tests_runtime ${RUNTIME_TEST_SOURCES})
# SDL3: the tests push SDL events to the platform.
target_link_libraries(tests_runtime PRIVATE runtime_host SDL3::SDL3 Boost::ut)
add_test(NAME tests_runtime COMMAND tests_runtime)
