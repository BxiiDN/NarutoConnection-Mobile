cmake_minimum_required(VERSION 3.22.1)
project(narutoconnection_native C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------- libnscore.so
# Native ARM64 audit/asset code: PE, ELF, CRI @UTF/CPK/CRILAYLA, NUCC/XFBIN.
add_library(nscore SHARED
    jni_bridge.cpp
    nscore/io.cpp
    nscore/pe.cpp
    nscore/elf.cpp
    nscore/cpk.cpp
    nscore/assets.cpp
    engine/jni_engine_assets.cpp
    engine/asset/nucc_cipher.cpp
    engine/asset/vfs.cpp
    engine/asset/xfbin.cpp
    engine/asset/ntp3.cpp
    engine/asset/nud.cpp
    engine/asset/skeleton.cpp
    engine/asset/anm.cpp
    engine/anim/animation.cpp)
target_include_directories(nscore PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(nscore PRIVATE -Wall -Wextra -Wno-missing-field-initializers -O2)
target_link_libraries(nscore log)

# ---------------------------------------------------------------- libnscvkprobe.so
# Engine shaders: GLSL -> SPIR-V with the NDK's glslc at build time, embedded as C arrays.
find_program(NSC_GLSLC glslc HINTS ${ANDROID_NDK}/shader-tools/linux-x86_64 ${ANDROID_NDK}/shader-tools/darwin-x86_64
             ${ANDROID_NDK}/shader-tools/windows-x86_64 REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(NSC_SHADERS ${CMAKE_CURRENT_SOURCE_DIR}/engine/shaders)
set(NSC_GEN ${CMAKE_CURRENT_BINARY_DIR}/gen)
file(MAKE_DIRECTORY ${NSC_GEN})
add_custom_command(OUTPUT ${NSC_GEN}/engine_spv.h
    COMMAND ${NSC_GLSLC} -O --target-env=vulkan1.0 ${NSC_SHADERS}/mesh.vert -o ${NSC_GEN}/mesh.vert.spv
    COMMAND ${NSC_GLSLC} -O --target-env=vulkan1.0 ${NSC_SHADERS}/mesh.frag -o ${NSC_GEN}/mesh.frag.spv
    COMMAND ${NSC_GLSLC} -O --target-env=vulkan1.0 ${NSC_SHADERS}/shadow.vert -o ${NSC_GEN}/shadow.vert.spv
    COMMAND ${NSC_GLSLC} -O --target-env=vulkan1.0 ${NSC_SHADERS}/particle.vert -o ${NSC_GEN}/particle.vert.spv
    COMMAND ${NSC_GLSLC} -O --target-env=vulkan1.0 ${NSC_SHADERS}/particle.frag -o ${NSC_GEN}/particle.frag.spv
    COMMAND ${NSC_GLSLC} -O --target-env=vulkan1.0 ${NSC_SHADERS}/post.vert -o ${NSC_GEN}/post.vert.spv
    COMMAND ${NSC_GLSLC} -O --target-env=vulkan1.0 ${NSC_SHADERS}/bright.frag -o ${NSC_GEN}/bright.frag.spv
    COMMAND ${NSC_GLSLC} -O --target-env=vulkan1.0 ${NSC_SHADERS}/blur.frag -o ${NSC_GEN}/blur.frag.spv
    COMMAND ${NSC_GLSLC} -O --target-env=vulkan1.0 ${NSC_SHADERS}/composite.frag -o ${NSC_GEN}/composite.frag.spv
    COMMAND ${NSC_GLSLC} -O --target-env=vulkan1.0 ${NSC_SHADERS}/fxaa.frag -o ${NSC_GEN}/fxaa.frag.spv
    COMMAND ${NSC_GLSLC} -O --target-env=vulkan1.0 ${NSC_SHADERS}/sharpen.frag -o ${NSC_GEN}/sharpen.frag.spv
    COMMAND ${Python3_EXECUTABLE} ${NSC_SHADERS}/embed_spv.py ${NSC_GEN}/engine_spv.h
            mesh_vert_spv=${NSC_GEN}/mesh.vert.spv mesh_frag_spv=${NSC_GEN}/mesh.frag.spv shadow_vert_spv=${NSC_GEN}/shadow.vert.spv particle_vert_spv=${NSC_GEN}/particle.vert.spv particle_frag_spv=${NSC_GEN}/particle.frag.spv post_vert_spv=${NSC_GEN}/post.vert.spv bright_frag_spv=${NSC_GEN}/bright.frag.spv blur_frag_spv=${NSC_GEN}/blur.frag.spv composite_frag_spv=${NSC_GEN}/composite.frag.spv fxaa_frag_spv=${NSC_GEN}/fxaa.frag.spv sharpen_frag_spv=${NSC_GEN}/sharpen.frag.spv
    DEPENDS ${NSC_SHADERS}/mesh.vert ${NSC_SHADERS}/mesh.frag ${NSC_SHADERS}/shadow.vert ${NSC_SHADERS}/particle.vert ${NSC_SHADERS}/particle.frag ${NSC_SHADERS}/post.vert ${NSC_SHADERS}/bright.frag ${NSC_SHADERS}/blur.frag ${NSC_SHADERS}/composite.frag ${NSC_SHADERS}/fxaa.frag ${NSC_SHADERS}/sharpen.frag ${NSC_SHADERS}/frame.glsl ${NSC_SHADERS}/embed_spv.py)

add_library(nscvkprobe SHARED
    jni_vkprobe.cpp
    vkprobe/vk_probe.cpp
    nscore/io.cpp
    engine/render/renderer.cpp
    engine/render/selftest.cpp
    engine/anim/animation.cpp
    engine/runtime/android_runtime.cpp
    engine/runtime/diagnostics.cpp
    engine/runtime/thermal.cpp
    engine/runtime/jobs.cpp
    engine/runtime/audio.cpp
    engine/runtime/input.cpp
    engine/runtime/collision.cpp
    engine/runtime/particles.cpp
    engine/runtime/savestate.cpp
    engine/game/combat.cpp
    engine/asset/asset_manager.cpp
    engine/asset/open_formats.cpp
    engine/asset/vfs_overlay.cpp
    engine/asset/texdecode.cpp
    engine/asset/ntp3.cpp
    engine/runtime/game_viewer.cpp
    engine/asset/game_model.cpp
    engine/asset/vfs.cpp
    engine/asset/nucc_cipher.cpp
    engine/asset/xfbin.cpp
    engine/asset/nud.cpp
    engine/asset/skeleton.cpp
    nscore/cpk.cpp
    ${NSC_GEN}/engine_spv.h)
target_include_directories(nscvkprobe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${NSC_GEN})
target_compile_options(nscvkprobe PRIVATE -Wall -Wextra -Wno-missing-field-initializers -O2)
target_link_libraries(nscvkprobe log dl android aaudio)

# libadrenotools (BSD-2-Clause) — custom Vulkan driver loading without root.
# Only supported for arm64-v8a. Its hook libraries (libmain_hook.so etc.) are built as
# shared objects and packaged into nativeLibraryDir (requires useLegacyPackaging=true).
set(ADRENOTOOLS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../../../external/libadrenotools)
if(ANDROID_ABI STREQUAL "arm64-v8a" AND EXISTS ${ADRENOTOOLS_DIR}/CMakeLists.txt)
    add_subdirectory(${ADRENOTOOLS_DIR} ${CMAKE_CURRENT_BINARY_DIR}/adrenotools)
    target_link_libraries(nscvkprobe adrenotools)
    target_compile_definitions(nscvkprobe PRIVATE NSC_HAVE_ADRENOTOOLS=1)
    message(STATUS "libadrenotools: enabled")
else()
    message(WARNING "libadrenotools: NOT found or ABI ${ANDROID_ABI} unsupported — custom driver loading disabled")
endif()
