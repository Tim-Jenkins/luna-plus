# The renderer (Renderer.dll), a COM DLL loaded by Executive.dll, on SDL3's GPU API (#88,
# docs/adr/0004-sdl-gpu-renderer-reuses-the-d3d9-code.md): the sources of the DirectX 9 renderer
# (converted from 4DyuchiGX_Render.vcproj), compiled against sdlgpu/include's Direct3D 9 headers,
# which sdlgpu/*.cpp implement on SDL GPU. DirectX 9 itself is gone (docs/adr/0005).
set(RENDERER_SOURCES
  "dllmain.cpp"
  "factory.cpp"
  "hashsearch.cpp"
  "circle.cpp"
  "LMMeshObject.cpp"
  "font.cpp"
  "PLMeshObject.cpp"
  "VLMeshObject.cpp"
  "VLSMeshObject.cpp"
  "Base_facegroup.cpp"
  "BaseFontObject.cpp"
  "BaseMeshObject.cpp"
  "CTexture.cpp"
  "d3dtexture.cpp"
  "IndexBuffer.cpp"
  "LMFaceGRoup.cpp"
  "RenderTexture.cpp"
  "VertexBuffer.cpp"
  "VLFaceGroup.cpp"
  "HFieldManager.cpp"
  "HFieldObject.cpp"
  "3DSprite.cpp"
  "BiiBoard.cpp"
  "ImmMeshObject.cpp"
  "d3d_helper.cpp"
  "image.cpp"
  "TIF.CPP"
  "VariableBuffer.cpp"
  "CoD3DDevice.cpp"
  "D3DResourceBufferHeap.cpp"
  "D3DResourceManager.cpp"
  "IBCache.cpp"
  "IBHeap.cpp"
  "MaterialManager.cpp"
  "RenderTexturePool.cpp"
  "StaticD3DResourcePool.cpp"
  "StaticIBPool.cpp"
  "StaticVBPool.cpp"
  "texture_manager.cpp"
  "VBCache.cpp"
  "VBHeap.cpp"
  "RenderQ.cpp"
  "RenderTriBuffer.cpp"
  "SpriteBuffer.cpp"
  "TextBuffer.cpp"
  "ProjectionLight.cpp"
  "render_asm.cpp"
)
include("${CMAKE_CURRENT_SOURCE_DIR}/sdlgpu/Shaders.cmake")
find_package(SDL3 CONFIG REQUIRED)
find_package(Freetype REQUIRED)
set(GPU9_SOURCES
  "sdlgpu/Gpu9Device.cpp"
  "sdlgpu/Gpu9Formats.cpp"
  "sdlgpu/Gpu9Dx.cpp"
  "sdlgpu/Gpu9Font.cpp"
)
add_library(4DyuchiGX_Render SHARED ${RENDERER_SOURCES} ${GPU9_SOURCES}
  "sdlgpu/include/d3d9.h" "sdlgpu/include/d3d9types.h" "sdlgpu/include/d3dx9.h"
  "sdlgpu/Gpu9Internal.h" "sdlgpu/shaders/FixedFunction.hlsl")
if(WIN32)
  target_sources(4DyuchiGX_Render PRIVATE "4DyuchiGX_Render.def" "Script1.rc")
endif()
set_target_properties(4DyuchiGX_Render PROPERTIES OUTPUT_NAME Renderer)
# Listed to show in the IDE; shadercross compiles it (Shaders.cmake), not Visual Studio's FXC.
set_source_files_properties("sdlgpu/shaders/FixedFunction.hlsl" PROPERTIES HEADER_FILE_ONLY TRUE VS_TOOL_OVERRIDE "None")
target_compile_definitions(4DyuchiGX_Render PRIVATE _WINDOWS _USRDLL MY4DYUCHIGX_RENDER_EXPORTS)
target_include_directories(4DyuchiGX_Render PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/sdlgpu/include")
luna_sdlgpu_shaders(4DyuchiGX_Render "${CMAKE_CURRENT_SOURCE_DIR}/sdlgpu/shaders/FixedFunction.hlsl")
target_link_libraries(4DyuchiGX_Render PRIVATE 4DyuchiGXGFunc SDL3::SDL3 Freetype::Freetype)
luna_legacy_target(4DyuchiGX_Render MBCS)
luna_pointer_checks(4DyuchiGX_Render)
# The new code is standard C++: scoped for loops, and UTF-8 (it's ASCII).
if(MSVC)
  set_source_files_properties(${GPU9_SOURCES} PROPERTIES COMPILE_OPTIONS "/Zc:forScope;/source-charset:utf-8;/execution-charset:utf-8")
endif()
