# bgfx, bx and bimg through bgfx.cmake, plus bgfx_compile_shaders(). Included
# by src/Renderer when ENGINE_RENDERER_BGFX is ON. The first build compiles
# bgfx's shader compiler (shaderc, with tint/glslang/spirv-opt): it is slow.
include(FetchContent)

# Only bgfx, bx, bimg and shaderc: no examples, no other tools, no install.
set(BGFX_BUILD_EXAMPLES OFF)
set(BGFX_BUILD_TESTS OFF)
set(BGFX_INSTALL OFF)
set(BGFX_CUSTOM_TARGETS OFF)
set(BGFX_BUILD_TOOLS_GEOMETRY OFF)
set(BGFX_BUILD_TOOLS_TEXTURE OFF)
set(BGFX_BUILD_TOOLS_BIN2C OFF)   # shaderc --bin2c covers the embedded headers

FetchContent_Declare(
  bgfx
  GIT_REPOSITORY https://github.com/bkaradzic/bgfx.cmake.git
  GIT_TAG        v1.161.9495-578  # pinned: newer releases changed the init API
  GIT_SUBMODULES_RECURSE TRUE
)
# The coverage build adds --coverage to every target (cmake/Coverage.cmake):
# bgfx is not measured, so build it without, as a plain Debug build. Its
# targets take the directory's options when they are created, here.
get_directory_property(ENGINE_SAVED_COMPILE_OPTIONS COMPILE_OPTIONS)
get_directory_property(ENGINE_SAVED_LINK_OPTIONS LINK_OPTIONS)
set_directory_properties(PROPERTIES COMPILE_OPTIONS "" LINK_OPTIONS "")
FetchContent_MakeAvailable(bgfx)
set_directory_properties(PROPERTIES
  COMPILE_OPTIONS "${ENGINE_SAVED_COMPILE_OPTIONS}"
  LINK_OPTIONS "${ENGINE_SAVED_LINK_OPTIONS}")

# macOS: bgfx compiles its Metal/Cocoa sources (renderer_vk.cpp,
# renderer_webgpu.cpp, video_mtl.cpp) as Objective-C++ through a global
# -ObjC++. A compile cache (sccache, in CI) does not know that flag: it picks
# the language from the .cpp extension and passes -x c++, which overrides it.
# The -x form is one it reads and keeps. All of bgfx's sources are C++.
if(APPLE AND NOT XCODE)
  target_compile_options(bgfx PRIVATE -xobjective-c++)
endif()

# bgfx.cmake force-enables example-common along with its tools; nothing links it.
if(TARGET example-common)
  set_target_properties(example-common PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()

# bimg_decode (image file decoding: PNG, DDS, KTX, EXR, AVIF...) is only linked
# by bgfx's examples and texturec, both off; the engine loads images with stb.
# Out of "all", it is built only if a target links it. If one does: on Windows,
# its dav1d sources (C11, so MSVC's conforming preprocessor) fail on an
# undefined __has_include_next in dav1d's msvc/stdatomic.h; build them with
# /Zc:preprocessor- then.
if(TARGET bimg_decode)
  set_target_properties(bimg_decode PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()

# Only set by bgfx.cmake's installed config, not under FetchContent.
set(BGFX_SHADER_INCLUDE_PATH ${bgfx_SOURCE_DIR}/bgfx/src)
include(${bgfx_SOURCE_DIR}/cmake/bgfxToolUtils.cmake)

# Each host compiles shaders for its platform's default renderer: D3D11 shaders
# need the Windows compiler, Metal ones run on macOS only.
if(WIN32)
  set(ENGINE_BGFX_SHADER_PROFILES s_5_0 spirv)
elseif(APPLE)
  set(ENGINE_BGFX_SHADER_PROFILES metal)
else()
  set(ENGINE_BGFX_SHADER_PROFILES 430 spirv)
endif()
