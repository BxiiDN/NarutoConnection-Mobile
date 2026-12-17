cmake_minimum_required(VERSION 3.18)
project(nscore_host_tests CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(NSCORE ${CMAKE_CURRENT_SOURCE_DIR}/../../app/src/main/cpp/nscore)
add_executable(test_nscore test_nscore.cpp
    ${NSCORE}/io.cpp ${NSCORE}/pe.cpp ${NSCORE}/elf.cpp ${NSCORE}/cpk.cpp ${NSCORE}/assets.cpp)
target_include_directories(test_nscore PRIVATE ${NSCORE})
target_compile_options(test_nscore PRIVATE -Wall -Wextra -fsanitize=address,undefined -g)
target_link_options(test_nscore PRIVATE -fsanitize=address,undefined)

# Optional: Vulkan probe against the host loader (lavapipe in CI).
find_package(Vulkan QUIET)
if(Vulkan_FOUND)
    set(VKP ${CMAKE_CURRENT_SOURCE_DIR}/../../app/src/main/cpp/vkprobe)
    add_executable(test_vkprobe probe_main.cpp ${VKP}/vk_probe.cpp ${NSCORE}/io.cpp)
    target_include_directories(test_vkprobe PRIVATE ${VKP} ${Vulkan_INCLUDE_DIRS})
    target_compile_options(test_vkprobe PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
    target_link_libraries(test_vkprobe PRIVATE dl)
endif()

# Engine asset layer (cipher, VFS, XFBIN, NTP3, NUD, BC decode) with hand-built vectors.
set(ENGINE ${CMAKE_CURRENT_SOURCE_DIR}/../../app/src/main/cpp/engine)
set(CPPROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../app/src/main/cpp)
add_executable(test_engine_asset test_engine_asset.cpp
    ${ENGINE}/asset/nucc_cipher.cpp ${ENGINE}/asset/vfs.cpp ${ENGINE}/asset/xfbin.cpp ${ENGINE}/asset/ntp3.cpp
    ${ENGINE}/asset/nud.cpp ${ENGINE}/asset/texdecode.cpp ${ENGINE}/asset/skeleton.cpp ${ENGINE}/asset/anm.cpp ${ENGINE}/asset/game_model.cpp ${ENGINE}/anim/animation.cpp ${NSCORE}/io.cpp ${NSCORE}/cpk.cpp)
target_include_directories(test_engine_asset PRIVATE ${CPPROOT})
target_compile_options(test_engine_asset PRIVATE -Wall -Wextra -fsanitize=address,undefined -g)
target_link_options(test_engine_asset PRIVATE -fsanitize=address,undefined)

# Host CLI for the user's own install (not run in CI: needs game files).
add_executable(nsctool ../../tools/nsctool/nsctool.cpp
    ${ENGINE}/asset/nucc_cipher.cpp ${ENGINE}/asset/vfs.cpp ${ENGINE}/asset/xfbin.cpp ${ENGINE}/asset/ntp3.cpp ${ENGINE}/asset/texdecode.cpp
    ${ENGINE}/asset/nud.cpp ${ENGINE}/asset/skeleton.cpp ${ENGINE}/asset/anm.cpp ${ENGINE}/asset/game_model.cpp ${ENGINE}/anim/animation.cpp ${NSCORE}/io.cpp ${NSCORE}/cpk.cpp ${NSCORE}/assets.cpp)
target_include_directories(nsctool PRIVATE ${CPPROOT})

# Renderer self-test on the host Vulkan driver (lavapipe in CI). Needs Vulkan headers and glslc.
find_program(GLSLC glslc)
find_package(Python3 COMPONENTS Interpreter)
if(Vulkan_FOUND AND GLSLC AND Python3_FOUND)
    set(GEN ${CMAKE_CURRENT_BINARY_DIR}/gen)
    file(MAKE_DIRECTORY ${GEN})
    add_custom_command(OUTPUT ${GEN}/engine_spv.h
    COMMAND ${GLSLC} -O --target-env=vulkan1.0 ${ENGINE}/shaders/mesh.vert -o ${GEN}/mesh.vert.spv
    COMMAND ${GLSLC} -O --target-env=vulkan1.0 ${ENGINE}/shaders/mesh.frag -o ${GEN}/mesh.frag.spv
    COMMAND ${GLSLC} -O --target-env=vulkan1.0 ${ENGINE}/shaders/shadow.vert -o ${GEN}/shadow.vert.spv
    COMMAND ${GLSLC} -O --target-env=vulkan1.0 ${ENGINE}/shaders/particle.vert -o ${GEN}/particle.vert.spv
    COMMAND ${GLSLC} -O --target-env=vulkan1.0 ${ENGINE}/shaders/particle.frag -o ${GEN}/particle.frag.spv
    COMMAND ${GLSLC} -O --target-env=vulkan1.0 ${ENGINE}/shaders/post.vert -o ${GEN}/post.vert.spv
    COMMAND ${GLSLC} -O --target-env=vulkan1.0 ${ENGINE}/shaders/bright.frag -o ${GEN}/bright.frag.spv
    COMMAND ${GLSLC} -O --target-env=vulkan1.0 ${ENGINE}/shaders/blur.frag -o ${GEN}/blur.frag.spv
    COMMAND ${GLSLC} -O --target-env=vulkan1.0 ${ENGINE}/shaders/composite.frag -o ${GEN}/composite.frag.spv
    COMMAND ${GLSLC} -O --target-env=vulkan1.0 ${ENGINE}/shaders/fxaa.frag -o ${GEN}/fxaa.frag.spv
    COMMAND ${GLSLC} -O --target-env=vulkan1.0 ${ENGINE}/shaders/sharpen.frag -o ${GEN}/sharpen.frag.spv
    COMMAND ${Python3_EXECUTABLE} ${ENGINE}/shaders/embed_spv.py ${GEN}/engine_spv.h
            mesh_vert_spv=${GEN}/mesh.vert.spv mesh_frag_spv=${GEN}/mesh.frag.spv shadow_vert_spv=${GEN}/shadow.vert.spv particle_vert_spv=${GEN}/particle.vert.spv particle_frag_spv=${GEN}/particle.frag.spv post_vert_spv=${GEN}/post.vert.spv bright_frag_spv=${GEN}/bright.frag.spv blur_frag_spv=${GEN}/blur.frag.spv composite_frag_spv=${GEN}/composite.frag.spv fxaa_frag_spv=${GEN}/fxaa.frag.spv sharpen_frag_spv=${GEN}/sharpen.frag.spv
    DEPENDS ${ENGINE}/shaders/mesh.vert ${ENGINE}/shaders/mesh.frag ${ENGINE}/shaders/shadow.vert ${ENGINE}/shaders/particle.vert ${ENGINE}/shaders/particle.frag ${ENGINE}/shaders/post.vert ${ENGINE}/shaders/bright.frag ${ENGINE}/shaders/blur.frag ${ENGINE}/shaders/composite.frag ${ENGINE}/shaders/fxaa.frag ${ENGINE}/shaders/sharpen.frag ${ENGINE}/shaders/frame.glsl ${ENGINE}/shaders/embed_spv.py)
    add_executable(test_renderer test_renderer.cpp ${ENGINE}/render/renderer.cpp ${ENGINE}/render/selftest.cpp ${ENGINE}/anim/animation.cpp
        ${ENGINE}/asset/texdecode.cpp ${ENGINE}/asset/ntp3.cpp ${NSCORE}/io.cpp ${GEN}/engine_spv.h)
    target_include_directories(test_renderer PRIVATE ${CPPROOT} ${GEN} ${Vulkan_INCLUDE_DIRS})
    target_compile_options(test_renderer PRIVATE -Wall -Wextra -Wno-missing-field-initializers -g)
    target_link_libraries(test_renderer PRIVATE dl)
endif()

# Engine runtime modules (diagnostics, thermal governor, jobs/cache, mixer, input).
add_executable(test_runtime test_runtime.cpp ${ENGINE}/runtime/diagnostics.cpp ${ENGINE}/runtime/thermal.cpp
    ${ENGINE}/runtime/jobs.cpp ${ENGINE}/runtime/audio.cpp ${ENGINE}/runtime/input.cpp ${ENGINE}/runtime/collision.cpp ${ENGINE}/runtime/particles.cpp)
target_include_directories(test_runtime PRIVATE ${CPPROOT})
target_compile_options(test_runtime PRIVATE -Wall -Wextra -g -fsanitize=address,undefined)
target_link_options(test_runtime PRIVATE -fsanitize=address,undefined)
find_package(Threads REQUIRED)
target_link_libraries(test_runtime PRIVATE Threads::Threads)

add_executable(test_game test_game.cpp ${ENGINE}/game/combat.cpp ${ENGINE}/runtime/collision.cpp ${ENGINE}/runtime/savestate.cpp
    ${ENGINE}/runtime/jobs.cpp ${ENGINE}/asset/asset_manager.cpp ${ENGINE}/asset/open_formats.cpp ${ENGINE}/asset/vfs_overlay.cpp)
target_include_directories(test_game PRIVATE ${CPPROOT})
target_compile_options(test_game PRIVATE -Wall -Wextra -g -fsanitize=address,undefined)
target_link_options(test_game PRIVATE -fsanitize=address,undefined)
target_link_libraries(test_game PRIVATE Threads::Threads)
