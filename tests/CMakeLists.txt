# One folder per module, mirroring src/. One test executable per module.
find_package(ut CONFIG REQUIRED)

add_subdirectory(ECS)
add_subdirectory(Renderer)
add_subdirectory(Engine)
add_subdirectory(Platform)
if(ENGINE_BUILD_GUI)
  add_subdirectory(Editor)
endif()
# The runtime's host code (apps/runtime), when the executables are built.
if(TARGET runtime_host)
  add_subdirectory(Runtime)
endif()
