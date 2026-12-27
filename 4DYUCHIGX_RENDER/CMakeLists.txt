# Converted from 4DyuchiGX_Render.vcproj (Release|Win32). Direct3D 9 renderer, a COM DLL
# loaded by Executive.dll. Uses the DirectX SDK (March 2009) bundled in d3d9/; at runtime it
# needs d3dx9_41.dll from the DirectX End-User Runtime.
set(RENDERER_SOURCES
  "dllmain.cpp"
  "factory.cpp"
  "hashsearch.cpp"
  "Script1.rc"
  "circle.cpp"
  "LMMeshObject.cpp"
  "font.cpp"
  "FontCache.cpp"
  "FontHash.cpp"
  "FontObject.cpp"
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
add_library(4DyuchiGX_Render SHARED "4DyuchiGX_Render.def" ${RENDERER_SOURCES})
set_target_properties(4DyuchiGX_Render PROPERTIES OUTPUT_NAME Renderer)
target_compile_definitions(4DyuchiGX_Render PRIVATE _WINDOWS _USRDLL MY4DYUCHIGX_RENDER_EXPORTS)
target_include_directories(4DyuchiGX_Render PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/d3d9/Include")
target_link_directories(4DyuchiGX_Render PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/d3d9/Lib/x64")
target_link_libraries(4DyuchiGX_Render PRIVATE 4DyuchiGXGFunc d3d9 d3dx9)
luna_legacy_target(4DyuchiGX_Render MBCS)
luna_pointer_checks(4DyuchiGX_Render)

# The renderer on SDL3's GPU API (#88, docs/adr/0004-sdl-gpu-renderer-reuses-the-d3d9-code.md):
# the same sources, compiled against sdlgpu/include's Direct3D 9 headers, which sdlgpu/*.cpp
# implement on SDL GPU. The client loads it instead of Renderer.dll with --renderer sdlgpu or
# LUNA_RENDERER=sdlgpu.
include("${CMAKE_CURRENT_SOURCE_DIR}/sdlgpu/Shaders.cmake")
find_package(SDL3 CONFIG REQUIRED)
find_package(Freetype REQUIRED)
set(GPU9_SOURCES
  "sdlgpu/Gpu9Device.cpp"
  "sdlgpu/Gpu9Formats.cpp"
  "sdlgpu/Gpu9Dx.cpp"
  "sdlgpu/Gpu9Font.cpp"
)
add_library(4DyuchiGX_RenderGPU SHARED "sdlgpu/RendererGPU.def" ${RENDERER_SOURCES} ${GPU9_SOURCES}
  "sdlgpu/include/d3d9.h" "sdlgpu/include/d3d9types.h" "sdlgpu/include/d3dx9.h"
  "sdlgpu/Gpu9Internal.h" "sdlgpu/shaders/FixedFunction.hlsl")
set_target_properties(4DyuchiGX_RenderGPU PROPERTIES OUTPUT_NAME RendererGPU)
# Listed to show in the IDE; shadercross compiles it (Shaders.cmake), not Visual Studio's FXC.
set_source_files_properties("sdlgpu/shaders/FixedFunction.hlsl" PROPERTIES HEADER_FILE_ONLY TRUE VS_TOOL_OVERRIDE "None")
target_compile_definitions(4DyuchiGX_RenderGPU PRIVATE _WINDOWS _USRDLL MY4DYUCHIGX_RENDER_EXPORTS LUNA_RENDERER_SDLGPU)
target_include_directories(4DyuchiGX_RenderGPU PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/sdlgpu/include")
luna_sdlgpu_shaders(4DyuchiGX_RenderGPU "${CMAKE_CURRENT_SOURCE_DIR}/sdlgpu/shaders/FixedFunction.hlsl")
target_link_libraries(4DyuchiGX_RenderGPU PRIVATE 4DyuchiGXGFunc SDL3::SDL3 Freetype::Freetype)
luna_legacy_target(4DyuchiGX_RenderGPU MBCS)
luna_pointer_checks(4DyuchiGX_RenderGPU)
# The new code is standard C++: scoped for loops, and UTF-8 (it's ASCII).
set_source_files_properties(${GPU9_SOURCES} PROPERTIES COMPILE_OPTIONS "/Zc:forScope;/source-charset:utf-8;/execution-charset:utf-8")
