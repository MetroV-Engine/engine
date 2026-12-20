# One folder per module, mirroring src/. One test executable per module.
find_package(ut CONFIG REQUIRED)

add_subdirectory(ECS)
if(ENGINE_BUILD_RENDERER)
  add_subdirectory(Renderer)
endif()
add_subdirectory(Engine)
if(ENGINE_BUILD_GUI)
  add_subdirectory(Editor)
endif()
# The runtime's host code (apps/runtime), when the executables are built.
if(TARGET runtime_host)
  add_subdirectory(Runtime)
endif()
