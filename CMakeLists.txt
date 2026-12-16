cmake_minimum_required(VERSION 3.20)
if(NOT CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE ${CMAKE_CURRENT_SOURCE_DIR}/cmake/i686-w64-mingw32.cmake)
endif()
project(rogue_re C)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# The game was written in C (MSVC 5): the decomp is C too. gnu23: bool, nullptr, static_assert, enums with a fixed type and
# anonymous structs/unions.
set(CMAKE_C_STANDARD 23)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_C_STANDARD_REQUIRED ON)
add_compile_options(-include ${CMAKE_CURRENT_SOURCE_DIR}/include/re/prelude.h)
# MSVC 5 assumed neither strict aliasing nor undefined signed overflow, and the decompiled code reads the same
# memory through different types everywhere. GCC miscompiled Model_RelocObjects without this (it used the value from
# before the relocation).
add_compile_options(-fno-strict-aliasing -fwrapv)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# rogue_re.dll: hook runtime + decompiled game code. Loaded by the patched
# "ROGUE SQUADRON.EXE" (see tools/patch_exe.py); redirects original functions
# to the replacements in src/.
file(GLOB_RECURSE RE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.c)
# Work in progress that does not compile yet: name it *.wip.c, or
# exclude it locally with -DRE_EXCLUDE_REGEX='...'.
set(RE_EXCLUDE_REGEX "\\.wip\\.c$" CACHE STRING "regex of src files to leave out")
list(FILTER RE_SOURCES EXCLUDE REGEX "${RE_EXCLUDE_REGEX}")
# EXE variant (README "Version"): OFF = CD / update 1.2, ON = GOG/Steam (no-CD + frame-buffer
# lock patch). Code differences are `#ifdef RE_GOG` branches.
option(RE_GOG "build the GOG/Steam variant" OFF)
if(RE_GOG)
    add_compile_definitions(RE_GOG)
endif()

# Our own safer variants of the original code (no setjmp/longjmp trick, no uninitialised reads, null
# checks where the original crashes). Default OFF = the original behaviour. See docs/deviations.md.
option(RE_FIXES "use our safer variants instead of the original behaviour" OFF)
if(RE_FIXES)
    add_compile_definitions(RE_FIXES)
endif()

# Standalone EXE, stage 1: our functions call each other directly instead of through the original addresses
# (include/re/hook.h). Same behaviour; hooks stay for the EXE's leftover code.
option(RE_DIRECT "link calls between our functions directly" OFF)

add_library(rogue_re SHARED ${RE_SOURCES} src/re/rogue_re.def)
set_target_properties(rogue_re PROPERTIES PREFIX "" OUTPUT_NAME rogue_re)
target_include_directories(rogue_re PRIVATE include types)
target_compile_options(rogue_re PRIVATE
    -Wall -Wno-unused-function)
if(RE_DIRECT)
    target_compile_definitions(rogue_re PRIVATE RE_DIRECT)
endif()
if(RE_DIRECT)
    # The libraries the game was linked with (src/re/libs.c), built as they are: old C, no decomp prelude.
    file(GLOB RE_THIRD_PARTY ${CMAKE_CURRENT_SOURCE_DIR}/third_party/zlib-1.0.9/*.c
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/jpeg-6b/*.c)
    add_library(re_third_party STATIC ${RE_THIRD_PARTY})
    set_target_properties(re_third_party PROPERTIES C_STANDARD 90)
    target_compile_options(re_third_party PRIVATE -w)
    target_include_directories(re_third_party PRIVATE third_party/zlib-1.0.9 third_party/jpeg-6b)
    target_link_libraries(rogue_re PRIVATE re_third_party ddraw dsound dinput dxguid)
endif()
# Self-contained DLL: only system DLLs (kernel32, msvcrt, user32) at runtime.
# Image base far above the game's 0x400000-0x7FF000 image.
target_link_options(rogue_re PRIVATE -static -static-libgcc
    -Wl,--image-base,0x10000000 -Wl,--enable-stdcall-fixup)

# wshot.exe: tiny in-Wine screenshot tool (captures the Wine virtual desktop).
add_executable(wshot tools/wshot/wshot.c)
target_link_options(wshot PRIVATE -static -mwindows)
target_link_libraries(wshot PRIVATE gdi32 user32)

# rogue_camfix.dll: standalone fix of the original chase camera falling behind the craft
# (src/main/camera.c, FIX comments). Only the hook runtime and that file. Shipped inside
# the patcher built by tools/camfix/build.sh.
add_library(rogue_camfix SHARED src/re/dllmain.c src/re/hook.c src/re/variants.c src/main/camera.c
    tools/camfix/orig_math.c src/re/rogue_re.def)
set_target_properties(rogue_camfix PROPERTIES PREFIX "" OUTPUT_NAME rogue_camfix)
target_include_directories(rogue_camfix PRIVATE include types)
target_compile_definitions(rogue_camfix PRIVATE RE_NO_REPLAY)
target_compile_options(rogue_camfix PRIVATE -O2 -Wall -Wno-unused-function)
target_link_options(rogue_camfix PRIVATE -static -static-libgcc -s
    -Wl,--image-base,0x10000000 -Wl,--enable-stdcall-fixup)

# IFORCE2.dll: the same camera fix as a proxy of the game's own IFORCE2.dll (original renamed to
# IFORCE2_orig.dll), so the EXE stays unchanged: needed for Steam (SteamStub refuses a
# modified EXE), works for every variant.
add_library(iforce2_camfix SHARED src/re/dllmain.c src/re/hook.c src/re/variants.c
    src/main/camera.c tools/camfix/orig_math.c tools/camfix/iforce2_proxy.c
    tools/camfix/iforce2_proxy.def)
set_target_properties(iforce2_camfix PROPERTIES PREFIX "" OUTPUT_NAME IFORCE2)
target_include_directories(iforce2_camfix PRIVATE include types)
target_compile_definitions(iforce2_camfix PRIVATE RE_NO_REPLAY)
target_compile_options(iforce2_camfix PRIVATE -O2 -Wall -Wno-unused-function)
target_link_options(iforce2_camfix PRIVATE -static -static-libgcc -s
    -Wl,--image-base,0x10000000 -Wl,--enable-stdcall-fixup)
