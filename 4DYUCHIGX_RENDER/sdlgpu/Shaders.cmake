# Compiles the fixed-function shaders (shaders/FixedFunction.hlsl) for the backends SDL GPU has on
# the platform, with SDL_shadercross from vcpkg (a host tool), and embeds them in a generated
# header, Gpu9Shaders.h. Only the HLSL is in the repository.
#   Windows: DXIL and DXBC (Direct3D 12), SPIR-V (Vulkan) and MSL. macOS: MSL (Metal).
#
# shadercross reads HLSL with DirectX's shader compiler (DXC), which vcpkg builds only for Windows
# and Linux. On macOS its shadercross is built without DXC, so glslang (vcpkg, a host tool too)
# compiles the HLSL to SPIR-V, and shadercross translates that to MSL as it would DXC's
# (docs/adr/0007-macos-shaders-glslang-then-shadercross.md).

# luna_shader_command(<blob> <format> <stage> <source> <depends> <define>...): a custom command
# that compiles <source> for one stage to <blob> in <format>.
function(luna_shader_command blob format stage source depends)
  set(defines ${ARGN})
  get_filename_component(dir "${blob}" DIRECTORY)
  get_filename_component(name "${blob}" NAME)
  if(LUNA_GLSLANG)
    # HLSL to SPIR-V with glslang, then SPIR-V to the format with shadercross.
    if(stage STREQUAL "vertex")
      set(glslang_stage vert)
    else()
      set(glslang_stage frag)
    endif()
    set(spirv "${blob}.spv")
    add_custom_command(OUTPUT "${blob}"
      COMMAND "${CMAKE_COMMAND}" -E make_directory "${dir}"
      COMMAND "${LUNA_GLSLANG}" -D -V --quiet -e main -S ${glslang_stage} ${defines} "${source}" -o "${spirv}"
      COMMAND "${LUNA_SHADERCROSS}" "${spirv}" -s SPIRV -d ${format} -t ${stage} -e main -o "${blob}"
      DEPENDS "${source}" ${depends}
      COMMENT "glslang, shadercross: ${name}"
      VERBATIM)
  else()
    add_custom_command(OUTPUT "${blob}"
      COMMAND "${CMAKE_COMMAND}" -E make_directory "${dir}"
      COMMAND "${LUNA_SHADERCROSS}" "${source}" -s HLSL -d ${format} -t ${stage} -e main ${defines} -o "${blob}"
      DEPENDS "${source}" ${depends}
      COMMENT "shadercross: ${name}"
      VERBATIM)
  endif()
endfunction()

function(luna_sdlgpu_shaders target source)
  # In the host triplet's tools. VCPKG_HOST_TRIPLET is only a CMake variable when it is given on
  # the command line (an x64 build on Windows on Arm), so look in every triplet's too.
  set(hints)
  if(VCPKG_HOST_TRIPLET)
    list(APPEND hints "${VCPKG_INSTALLED_DIR}/${VCPKG_HOST_TRIPLET}/tools/sdl3-shadercross")
  endif()
  file(GLOB tool_dirs LIST_DIRECTORIES true "${VCPKG_INSTALLED_DIR}/*/tools/sdl3-shadercross")
  list(APPEND hints ${tool_dirs})
  find_program(LUNA_SHADERCROSS shadercross
    HINTS ${hints}
    NO_DEFAULT_PATH)
  if(NOT LUNA_SHADERCROSS)
    message(FATAL_ERROR "shadercross not found: vcpkg installs it (sdl3-shadercross, a host dependency in vcpkg.json).")
  endif()
  if(APPLE)
    set(formats MSL)
    list(TRANSFORM hints REPLACE "sdl3-shadercross$" "glslang")
    find_program(LUNA_GLSLANG glslangValidator
      HINTS ${hints}
      NO_DEFAULT_PATH)
    if(NOT LUNA_GLSLANG)
      message(FATAL_ERROR "glslangValidator not found: vcpkg installs it (glslang[tools], a host dependency in vcpkg.json).")
    endif()
  else()
    set(formats DXIL DXBC SPIRV MSL)
  endif()

  set(out "${CMAKE_CURRENT_BINARY_DIR}/sdlgpu-shaders")
  set(blobs)
  set(embed_args)
  foreach(format IN LISTS formats)
    string(TOLOWER "${format}" ext)
    foreach(stage vertex fragment)
      if(stage STREQUAL "vertex")
        set(define VERTEX)
        set(prefix vs)
      else()
        set(define FRAGMENT)
        set(prefix fs)
      endif()
      set(blob "${out}/${prefix}.${ext}")
      luna_shader_command("${blob}" ${format} ${stage} "${source}" "" -D${define})
      list(APPEND blobs "${blob}")
      list(APPEND embed_args "gpu9_${prefix}_${ext}=${blob}")
    endforeach()
  endforeach()

  # Fragment shaders for the set-ups in Cascades.txt, and Gpu9Cascades.h, their table.
  get_filename_component(dir "${source}" DIRECTORY)
  set(cascades_file "${dir}/Cascades.txt")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${cascades_file}")
  file(STRINGS "${cascades_file}" lines REGEX "^[0-9a-fA-F]")
  set(table "")
  set(index 0)
  foreach(line IN LISTS lines)
    string(REGEX MATCHALL "[0-9a-fA-F]+/[0-9a-fA-F]+/[0-9a-fA-F]+" stages "${line}")
    list(LENGTH stages count)
    set(defines "-DCASCADE_STAGES=${count}")
    set(state "")
    set(s 0)
    foreach(stage IN LISTS stages)
      string(REPLACE "/" ";" parts "${stage}")
      list(GET parts 0 x)
      list(GET parts 1 y)
      list(GET parts 2 w)
      list(APPEND defines "-DC${s}X=0x${x}" "-DC${s}Y=0x${y}" "-DC${s}W=0x${w}")
      string(APPEND state "{0x${x}u, 0x${y}u, 0x${w}u}, ")
      math(EXPR s "${s} + 1")
    endforeach()
    string(APPEND table "  { ${count}, { ${state}} },\n")
    foreach(format IN LISTS formats)
      string(TOLOWER "${format}" ext)
      set(blob "${out}/fs${index}.${ext}")
      luna_shader_command("${blob}" ${format} fragment "${source}" "${cascades_file}" -DFRAGMENT ${defines})
      list(APPEND blobs "${blob}")
      list(APPEND embed_args "gpu9_fs${index}_${ext}=${blob}")
    endforeach()
    math(EXPR index "${index} + 1")
  endforeach()
  set(cascades_header "${out}/Gpu9Cascades.h")
  set(text "// Generated by Shaders.cmake from shaders/Cascades.txt.\n")
  string(APPEND text "struct Gpu9Cascade { unsigned stages; unsigned state[4][3]; };\n")
  string(APPEND text "static const Gpu9Cascade gpu9_cascades[] = {\n${table}};\n")
  foreach(format IN LISTS formats)
    string(TOLOWER "${format}" ext)
    set(codes "")
    set(sizes "")
    math(EXPR last "${index} - 1")
    foreach(i RANGE ${last})
      string(APPEND codes "gpu9_fs${i}_${ext}, ")
      string(APPEND sizes "sizeof(gpu9_fs${i}_${ext}), ")
    endforeach()
    string(APPEND text "static const unsigned char* const gpu9_cascade_${ext}[] = { ${codes}};\n")
    string(APPEND text "static const size_t gpu9_cascade_${ext}_size[] = { ${sizes}};\n")
  endforeach()
  file(CONFIGURE OUTPUT "${cascades_header}" CONTENT "${text}" @ONLY)

  list(JOIN embed_args "|" embed_list)
  set(header "${out}/Gpu9Shaders.h")
  add_custom_command(OUTPUT "${header}"
    COMMAND "${CMAKE_COMMAND}" "-DOUTPUT=${header}" "-DBLOBS=${embed_list}" -P "${LUNA_ROOT}/4DYUCHIGX_RENDER/sdlgpu/EmbedShaders.cmake"
    DEPENDS ${blobs} "${LUNA_ROOT}/4DYUCHIGX_RENDER/sdlgpu/EmbedShaders.cmake"
    COMMENT "Embedding the shaders in Gpu9Shaders.h"
    VERBATIM)
  target_sources(${target} PRIVATE "${header}" "${cascades_header}")
  target_include_directories(${target} PRIVATE "${out}")
  list(TRANSFORM formats PREPEND GPU9_SHADERS_)
  target_compile_definitions(${target} PRIVATE ${formats})
endfunction()
