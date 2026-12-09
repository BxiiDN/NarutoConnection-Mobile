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
    nscore/assets.cpp)
target_include_directories(nscore PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(nscore PRIVATE -Wall -Wextra -Wno-missing-field-initializers -O2)
target_link_libraries(nscore log)

# ---------------------------------------------------------------- libnscvkprobe.so
add_library(nscvkprobe SHARED
    jni_vkprobe.cpp
    vkprobe/vk_probe.cpp
    nscore/io.cpp)
target_include_directories(nscvkprobe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(nscvkprobe PRIVATE -Wall -Wextra -Wno-missing-field-initializers -O2)
target_link_libraries(nscvkprobe log dl)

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
