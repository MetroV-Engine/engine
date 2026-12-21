# Final executables. Each one links only the module(s) it needs.
# The games first: the runtime links them when they exist (until plugins).
if(ENGINE_BUILD_SOKOBAN)
  add_subdirectory(sokoban)
endif()
# The playground game; its executable also needs the editor.
add_subdirectory(playground)
add_subdirectory(runtime)

if(ENGINE_BUILD_GUI)
  add_subdirectory(editor)
  add_subdirectory(examples)
endif()
