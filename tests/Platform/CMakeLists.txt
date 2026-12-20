# Tests of the SDL3 platform layer (src/Platform/Sdl: the window, the base
# path). Headless: SDL's dummy video driver, no display needed.
file(GLOB_RECURSE PLATFORM_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
find_package(SDL3 CONFIG REQUIRED)
add_executable(tests_platform ${PLATFORM_TEST_SOURCES})
# SDL3: the tests push SDL events to the platform.
target_link_libraries(tests_platform PRIVATE engine_platform_sdl SDL3::SDL3 Boost::ut)
add_test(NAME tests_platform COMMAND tests_platform)
