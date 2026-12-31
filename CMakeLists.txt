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
add_compile_options(-include ${CMAKE_CURRENT_SOURCE_DIR}/src/re/prelude.h)
# MSVC 5 assumed neither strict aliasing nor undefined signed overflow, and the decompiled code reads the same
# memory through different types everywhere. GCC miscompiled Model_RelocObjects without this (it used the value from
# before the relocation).
add_compile_options(-fno-strict-aliasing -fwrapv)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
if(RE_ORIGINAL_EXE MATCHES "(^|/)none$")    # may be given to others: no paths of this computer in it, the libraries' neither
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS_INIT}")   # C++ comes later (enable_language), and would leave the toolchain's own out
    foreach(lang C CXX)
        string(APPEND CMAKE_${lang}_FLAGS " -ffile-prefix-map=${CMAKE_BINARY_DIR}=build -ffile-prefix-map=${CMAKE_CURRENT_SOURCE_DIR}=.")
    endforeach()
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
# RE_S30 (cmake/armv7-s30.cmake): the PocketGo S30's screen and renderer (src/s30) in place of bgfx's.
option(RE_S30 "the PocketGo S30 build" OFF)
# RE_64 (cmake/x86_64-linux.cmake, cmake/x86_64-w64-mingw32.cmake, cmake/arm64-macos.cmake): a 64-bit program. See docs/building.md.
option(RE_64 "64-bit build" OFF)
# RE_3DS (cmake/armv6-3ds.cmake): the Nintendo 3DS, drawn by CitroGX (src/n3ds) in place of bgfx. With a Linux toolchain the same
# renderer on CitroGX's software PICA200, to see its pictures on a computer.
option(RE_3DS "the Nintendo 3DS build" OFF)
option(RE_3DS_DEBUG "a port in the 3DS program for its developer (src/n3ds/n3ds_debug.c); not for builds that others get" OFF)
if(RE_S30 OR RE_3DS)
    list(FILTER RE_SOURCES EXCLUDE REGEX "/src/bgfx_glue/modern_dev\\.c$")
endif()
if(NOT RE_S30)
    list(FILTER RE_SOURCES EXCLUDE REGEX "/src/s30/")
endif()
if(RE_3DS)
    list(FILTER RE_SOURCES EXCLUDE REGEX "/src/vr/")
    if(NOT NINTENDO_3DS)
        list(FILTER RE_SOURCES EXCLUDE REGEX "/src/n3ds/n3ds_(sys|debug)\\.c$")
    elseif(NOT RE_3DS_DEBUG)
        list(FILTER RE_SOURCES EXCLUDE REGEX "/src/n3ds/n3ds_debug\\.c$")
    endif()
else()
    list(FILTER RE_SOURCES EXCLUDE REGEX "/src/n3ds/")
endif()
if(WIN32)
    list(FILTER RE_SOURCES EXCLUDE REGEX "/src/linux/")
    set(RE_STANDALONE_DEFAULT OFF)
else()
    # Native Linux: -DCMAKE_TOOLCHAIN_FILE=cmake/i686-linux.cmake. src/linux has the Windows functions, the window code too.
    list(FILTER RE_SOURCES EXCLUDE REGEX "/src/dx_glue/windowed\\.c$")
    set(RE_STANDALONE_DEFAULT ON)
endif()
# What to build. OFF: rogue_re.dll, which hooks the original EXE (the reference build). ON: the standalone
# "Rogue Squadron RE.exe", with the game's data taken from your own copy of the original EXE (tools/make_image.py).
option(RE_STANDALONE "build the standalone EXE instead of the hook DLL" ${RE_STANDALONE_DEFAULT})
set(RE_ORIGINAL_EXE "${CMAKE_CURRENT_SOURCE_DIR}/../work/game/original.exe" CACHE FILEPATH
    "your original ROGUE SQUADRON.EXE (1.2, CD or GOG), for RE_STANDALONE")

# Behaviour. Everything OFF = the code of the 1.2 update. The switches are independent. See docs/versions.md and
# docs/deviations.md.
#   RE_V10    the code of the first release, 1.0, where it differs from 1.2 (still with the data of the 1.2 EXE)
#   RE_GOG    the two patches of the GOG/Steam EXE: no CD check, no heap damage in the menus after a won mission
#   RE_FIXES  crash fixes: that menu fix too, and our safer variants (no setjmp/longjmp trick, no uninitialised reads,
#             null checks where the original crashes)
#   RE_ENHANCEMENTS  things the original never did: the menus use the resolution chosen in the options,
#             the game runs on without the focus, Alt+Enter switches full screen
#   RE_N64    the game code of the N64 release (USA 1.0) where it differs from the PC, still with the PC's data and
#             platform code. Standalone only. See docs/n64.md
option(RE_V10 "1.0 behaviour instead of 1.2" OFF)
option(RE_N64 "the N64 release's game code where it differs from the PC" OFF)
if(RE_N64 AND NOT RE_STANDALONE)
    message(FATAL_ERROR "RE_N64 needs RE_STANDALONE")
endif()
option(RE_GOG "the two patches of the GOG/Steam EXE" ${RE_STANDALONE})
option(RE_FIXES "fix the original's crashes instead of keeping them" ${RE_STANDALONE})
option(RE_ENHANCEMENTS "improvements the original never had, such as menus at the chosen resolution" ${RE_STANDALONE})
#   RE_SCRIPTS  Lua scripts of mods (docs/mods.md), with LuaJIT. Standalone with RE_ENHANCEMENTS only. Without it a mod's ship flies, but
#             its ship.lua is not run.
if(RE_STANDALONE AND RE_ENHANCEMENTS)
    option(RE_SCRIPTS "Lua scripts of mods" ON)
endif()
#   RE_MODERN_RENDERER  a third renderer beside Glide and Direct3D 6, on bgfx: Direct3D 11/12, OpenGL or Vulkan.
#             Standalone only, in progress. The game takes -v d3d11, d3d12, opengl or vulkan.
#   RE_SDL    SDL3 in place of the old Windows interfaces, step by step (in progress; always on for Linux). So far: the settings
#             are in rogue_re.ini in the game's folder, not in the registry. Standalone with RE_MODERN_RENDERER only.
option(RE_SDL "SDL3 in place of the old Windows interfaces (in progress)" ${RE_STANDALONE_DEFAULT})
option(RE_MODERN_RENDERER "renderer on Direct3D 11/12, OpenGL and Vulkan (in progress)" ${RE_SDL})
#   RE_EDITOR  with RE_MODERN_RENDERER (Windows and Linux): the level editor (src/editor), started with -editor. Dear ImGui over bgfx.
option(RE_EDITOR "the level editor (-editor)" OFF)
#   RE_EDITOR_START  the program is the editor: it starts in it without -editor, and is the game with -game.
option(RE_EDITOR_START "with RE_EDITOR: start in the editor" OFF)
#   RE_APPIMAGE  Linux only: packs the program as an AppImage, for the Steam Deck for example. With the game's data from
#             RE_APPIMAGE_GAME_DIR; if that is empty, the AppImage looks for the data in the folder it is in.
option(RE_APPIMAGE "pack the Linux build as an AppImage" OFF)
cmake_path(GET RE_ORIGINAL_EXE PARENT_PATH RE_GAME_DIR_DEFAULT)
set(RE_APPIMAGE_GAME_DIR "${RE_GAME_DIR_DEFAULT}" CACHE STRING "the folder with BUNDLE.000 and DATA to pack, or empty")
if(RE_APPIMAGE AND WIN32)
    message(FATAL_ERROR "RE_APPIMAGE needs a Linux build: -DCMAKE_TOOLCHAIN_FILE=cmake/x86_64-linux.cmake or cmake/i686-linux.cmake")
endif()
#   RE_EMBED_DATA  Windows standalone only: the game's data (BUNDLE.nnn and DATA from RE_EMBED_GAME_DIR) go into the EXE,
#             which is then all there is to the game. It unpacks them to %LOCALAPPDATA%\Rogue Squadron RE and runs there:
#             the saves and rogue_re.ini are kept there too (src/re/embedded.c).
option(RE_EMBED_DATA "the game's data inside the EXE" OFF)
set(RE_EMBED_GAME_DIR "${RE_GAME_DIR_DEFAULT}" CACHE PATH "the folder with BUNDLE.000 and DATA to put into the EXE")
if(RE_EMBED_DATA AND NOT (WIN32 AND RE_STANDALONE))
    message(FATAL_ERROR "RE_EMBED_DATA needs the standalone EXE on Windows")
endif()
if(NOT WIN32 AND NOT (RE_STANDALONE AND RE_MODERN_RENDERER AND RE_SDL))
    message(FATAL_ERROR "on Linux there is only the standalone build with RE_MODERN_RENDERER and RE_SDL")
endif()
if(RE_SDL AND NOT (RE_STANDALONE AND RE_MODERN_RENDERER))
    message(FATAL_ERROR "RE_SDL needs RE_STANDALONE and RE_MODERN_RENDERER")
endif()
if(NOT RE_SDL)
    list(FILTER RE_SOURCES EXCLUDE REGEX "/src/sdl/")
endif()
if(RE_EDITOR AND NOT (RE_MODERN_RENDERER AND RE_ENHANCEMENTS))
    message(FATAL_ERROR "RE_EDITOR needs RE_MODERN_RENDERER and RE_ENHANCEMENTS")
endif()
if(RE_EDITOR_START)
    if(NOT RE_EDITOR)
        message(FATAL_ERROR "RE_EDITOR_START needs RE_EDITOR")
    endif()
    set_property(SOURCE src/editor/editor.c APPEND PROPERTY COMPILE_DEFINITIONS RE_EDITOR_START)
endif()
if(NOT RE_EDITOR)
    list(FILTER RE_SOURCES EXCLUDE REGEX "/src/editor/")
endif()
if(RE_MODERN_RENDERER AND NOT RE_STANDALONE)
    message(FATAL_ERROR "RE_MODERN_RENDERER needs RE_STANDALONE")
endif()
foreach(flag RE_V10 RE_N64 RE_GOG RE_FIXES RE_ENHANCEMENTS RE_SCRIPTS RE_MODERN_RENDERER RE_SDL RE_EDITOR RE_S30 RE_3DS RE_3DS_DEBUG RE_64)
    if(${flag})
        add_compile_definitions(${flag})
    endif()
endforeach()

if(RE_STANDALONE)
    if(ANDROID)
        add_library(rogue_re SHARED ${RE_SOURCES})     # the app loads it (tools/android)
    else()
    add_executable(rogue_re WIN32 ${RE_SOURCES})   # with symbols; "Rogue Squadron RE.exe" is the stripped copy
    endif()
else()
    add_library(rogue_re SHARED ${RE_SOURCES} src/re/rogue_re.def)
endif()
set_target_properties(rogue_re PROPERTIES PREFIX "" OUTPUT_NAME rogue_re)
target_include_directories(rogue_re PRIVATE src types)
target_compile_options(rogue_re PRIVATE
    -Wall -Wno-unused-function)
if(RE_STANDALONE)
    target_compile_definitions(rogue_re PRIVATE RE_STANDALONE)
    # The libraries the game was linked with (src/re/libs.c), plus INSANE's changes: old C, no decomp prelude.
    include(third_party/libs.cmake)
    add_library(re_third_party STATIC ${RE_ZLIB_SOURCES} ${RE_JPEG_SOURCES})
    set_target_properties(re_third_party PROPERTIES C_STANDARD 90)
    target_compile_options(re_third_party PRIVATE -w)
    target_include_directories(re_third_party PRIVATE ${RE_ZLIB_DIR} ${RE_JPEG_DIR})
    if(RE_SCRIPTS)
        include(third_party/luajit.cmake)
        target_link_libraries(rogue_re PRIVATE re_luajit)
        # src/craft/ship_script.c has the Lua files of assets/scripts in it.
        set(text "// Made by CMake from assets/scripts.\n")
        foreach(name class object ship)
            set(file ${CMAKE_CURRENT_SOURCE_DIR}/assets/scripts/${name}.lua)
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${file})
            file(READ ${file} bytes HEX)
            string(REGEX REPLACE "(..)" "0x\\1," bytes "${bytes}")
            string(APPEND text "static const unsigned char k_${name}Lua[] = {${bytes}};\n")
        endforeach()
        file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/scripts/script_files.h CONTENT "${text}" @ONLY)
        set_source_files_properties(src/craft/ship_script.c PROPERTIES INCLUDE_DIRECTORIES "${RE_LUAJIT_INCLUDE};${CMAKE_BINARY_DIR}/scripts")
    endif()
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    if(RE_64 AND WIN32)
        if(NOT RE_SDL)
            message(FATAL_ERROR "RE_64 needs RE_SDL")
        endif()
        include(cmake/options64.cmake)
    endif()
    if(RE_S30)
        include(cmake/s30.cmake)
        return()
    elseif(NINTENDO_3DS)
        include(cmake/3ds.cmake)
        return()
    elseif(NOT WIN32)
        include(cmake/linux.cmake)
        return()
    endif()
    find_program(RE_DLLTOOL NAMES ${CMAKE_DLLTOOL} ${TOOLCHAIN_PREFIX}-dlltool i686-w64-mingw32-dlltool REQUIRED)
    set(RE_IFORCE_LIB ${CMAKE_BINARY_DIR}/libiforce2.a)
    add_custom_command(OUTPUT ${RE_IFORCE_LIB}
        COMMAND ${RE_DLLTOOL} -d ${CMAKE_CURRENT_SOURCE_DIR}/cmake/iforce2.def -l ${RE_IFORCE_LIB}
        DEPENDS cmake/iforce2.def VERBATIM)
    # The original's data, as an object that the linker places like any other (RE_ADDR in src/re/hook.h).
    enable_language(ASM)
    set(RE_IMAGE ${CMAKE_BINARY_DIR}/re_image.S)
    set(RE_IMAGE_EXE ${RE_ORIGINAL_EXE})
    if(RE_ORIGINAL_EXE MATCHES "(^|/)none$")   # without the original's data: src/sdl/find_game.c. CMake makes a path of the word.
        if(NOT RE_SDL)
            message(FATAL_ERROR "RE_ORIGINAL_EXE=none: on Windows only with RE_SDL")
        endif()
        set(RE_ORIGINAL_EXE none)
        set(RE_IMAGE_EXE "")
        target_compile_definitions(rogue_re PRIVATE RE_NO_ORIGINAL)
        enable_language(RC)
        set(RE_OWN_ICON ${CMAKE_BINARY_DIR}/own_icon.rc)
        add_custom_command(OUTPUT ${RE_OWN_ICON}
            COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tools/own_icon.py ${RE_OWN_ICON} DEPENDS tools/own_icon.py tools/icon/rs3d.ico VERBATIM)
        target_sources(rogue_re PRIVATE ${RE_OWN_ICON})
    endif()
    add_custom_command(OUTPUT ${RE_IMAGE}
        COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_image.py ${RE_ORIGINAL_EXE}
            ${CMAKE_CURRENT_SOURCE_DIR}/src ${RE_IMAGE} $<$<BOOL:${RE_64}>:pe64>
        DEPENDS tools/make_image.py tools/image_layout.txt tools/exe_icon.py tools/own_icon.py tools/icon/rs3d.ico ${RE_IMAGE_EXE} ${RE_SOURCES} COMMAND_EXPAND_LISTS VERBATIM)
    set_source_files_properties(${RE_IMAGE} PROPERTIES COMPILE_OPTIONS "-x;assembler")
    if(RE_EMBED_DATA)
        set(RE_PACK ${CMAKE_BINARY_DIR}/re_data.S)
        file(GLOB_RECURSE RE_PACK_FILES CONFIGURE_DEPENDS ${RE_EMBED_GAME_DIR}/BUNDLE.* ${RE_EMBED_GAME_DIR}/DATA/*)
        add_custom_command(OUTPUT ${RE_PACK}
            COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tools/pack_data.py ${RE_EMBED_GAME_DIR} ${RE_PACK}
            DEPENDS tools/pack_data.py ${RE_PACK_FILES} VERBATIM)
        set_source_files_properties(${RE_PACK} PROPERTIES COMPILE_OPTIONS "-x;assembler")
        target_sources(rogue_re PRIVATE ${RE_PACK})
        target_compile_definitions(rogue_re PRIVATE RE_EMBED_DATA)
    endif()
    target_sources(rogue_re PRIVATE ${RE_IMAGE})
    if(NOT RE_SDL)   # with RE_SDL IFORCE2.dll is not needed: src/sdl/iforce.c, force feedback through SDL
        target_sources(rogue_re PRIVATE ${RE_IFORCE_LIB})
    endif()
    if(RE_MODERN_RENDERER)
        include(third_party/bgfx.cmake)
        target_link_libraries(rogue_re PRIVATE re_bgfx)
        if(RE_EDITOR)
            include(cmake/editor.cmake)
            target_link_libraries(rogue_re PRIVATE re_imgui)
        endif()
        # tests/renderer/run_bgfx_shaders.sh
        add_executable(bgfx_shaders EXCLUDE_FROM_ALL tests/renderer/bgfx_shaders.c)
        target_include_directories(bgfx_shaders PRIVATE src)
        target_link_libraries(bgfx_shaders PRIVATE re_bgfx)
        target_link_options(bgfx_shaders PRIVATE -static)
        add_executable(modern_driver EXCLUDE_FROM_ALL tests/renderer/modern_driver.c src/dx_glue/d3d_blit.c
            src/bgfx_glue/modern_dev.c src/bgfx_glue/modern_exec.c src/bgfx_glue/modern_tex.c src/bgfx_glue/modern_maps.c src/bgfx_glue/modern_options.c src/bgfx_glue/modern_rt.c src/bgfx_glue/modern_shade.c
            src/pc/option_pages.c)
        target_include_directories(modern_driver PRIVATE src)
        target_compile_definitions(modern_driver PRIVATE RE_STANDALONE RE_MODERN_RENDERER RE_FIXES RE_ENHANCEMENTS RE_NO_MODS_PAGE)
        target_link_libraries(modern_driver PRIVATE re_bgfx)
        target_link_options(modern_driver PRIVATE -static)
    endif()
    if(RE_SDL)
        include(cmake/sdl.cmake)
        target_link_libraries(rogue_re PRIVATE SDL3::SDL3-static)
        if(RE_MODERN_RENDERER)   # the settings of option_pages.c
            target_sources(modern_driver PRIVATE src/sdl/registry.c)
            target_link_libraries(modern_driver PRIVATE SDL3::SDL3-static)
        endif()
    endif()
    target_link_libraries(rogue_re PRIVATE re_third_party ddraw dsound dinput dxguid winmm ole32 shell32)
    if(NOT RE_SDL)
        target_link_libraries(rogue_re PRIVATE ${RE_IFORCE_LIB})
    endif()

    set(RE_IMAGE_BASE 0x400000 CACHE STRING "address of the standalone EXE (tools/check_image.py needs 0x10000000)")
    if(RE_64)
        target_link_options(rogue_re PRIVATE -static -static-libgcc)    # anywhere in memory
    else()
    # Header values as in the original EXE: fixed address, 1 MB stack and heap, subsystem version 4.0.
    target_link_options(rogue_re PRIVATE -static -static-libgcc -Wl,--enable-stdcall-fixup
        -Wl,--image-base,${RE_IMAGE_BASE} -Wl,--disable-dynamicbase -Wl,--disable-nxcompat -Wl,--disable-reloc-section
        "SHELL:-Xlinker --stack -Xlinker 0x100000,0x1000" "SHELL:-Xlinker --heap -Xlinker 0x100000,0x1000"
        -Wl,--major-subsystem-version,4 -Wl,--minor-subsystem-version,0)
    endif()
    if(RE_64)
        set(RE_EXE "${CMAKE_BINARY_DIR}/Rogue Squadron RE x64.exe")
    elseif(RE_SDL)
        set(RE_EXE "${CMAKE_BINARY_DIR}/Rogue Squadron RE SDL.exe")   # told apart from a build without SDL
    else()
        set(RE_EXE "${CMAKE_BINARY_DIR}/Rogue Squadron RE.exe")
    endif()
    add_custom_command(OUTPUT ${RE_EXE}
        COMMAND ${CMAKE_STRIP} -o ${RE_EXE} $<TARGET_FILE:rogue_re>
        DEPENDS rogue_re VERBATIM)
    add_custom_target(standalone ALL DEPENDS ${RE_EXE})
    # The Windows installer (tools/installer/rogue_re.nsi), with NSIS: --target installer. MSYS2 has it for mingw64 only.
    get_filename_component(RE_TOOLS_DIR ${CMAKE_C_COMPILER} DIRECTORY)
    find_program(RE_MAKENSIS makensis HINTS ${RE_TOOLS_DIR}/../../mingw64/bin)
    if(RE_MAKENSIS AND NOT RE_EMBED_DATA)
        set(RE_SETUP "${CMAKE_BINARY_DIR}/Rogue Squadron RE Setup.exe")
        file(TO_NATIVE_PATH ${RE_EXE} RE_NSIS_EXE)      # File wants backslashes on Windows
        file(TO_NATIVE_PATH ${RE_SETUP} RE_NSIS_OUT)
        add_custom_target(installer
            COMMAND ${RE_MAKENSIS} -V2 -WX -DEXE=${RE_NSIS_EXE} -DOUT=${RE_NSIS_OUT} ${CMAKE_CURRENT_SOURCE_DIR}/tools/installer/rogue_re.nsi
            DEPENDS standalone VERBATIM)
    endif()
    return()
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
add_library(rogue_camfix SHARED src/re/dllmain.c src/re/log.c src/re/hook.c src/main/camera.c
    tools/camfix/orig_math.c src/re/rogue_re.def)
set_target_properties(rogue_camfix PROPERTIES PREFIX "" OUTPUT_NAME rogue_camfix)
target_include_directories(rogue_camfix PRIVATE src types)
target_compile_definitions(rogue_camfix PRIVATE RE_NO_REPLAY)
target_compile_options(rogue_camfix PRIVATE -O2 -Wall -Wno-unused-function)
target_link_options(rogue_camfix PRIVATE -static -static-libgcc -s
    -Wl,--image-base,0x10000000 -Wl,--enable-stdcall-fixup)

# IFORCE2.dll: the same camera fix as a proxy of the game's own IFORCE2.dll (original renamed to
# IFORCE2_orig.dll), so the EXE stays unchanged: needed for Steam (SteamStub refuses a
# modified EXE), works for every variant.
add_library(iforce2_camfix SHARED src/re/dllmain.c src/re/log.c src/re/hook.c
    src/main/camera.c tools/camfix/orig_math.c tools/camfix/iforce2_proxy.c
    tools/camfix/iforce2_proxy.def)
set_target_properties(iforce2_camfix PROPERTIES PREFIX "" OUTPUT_NAME IFORCE2)
target_include_directories(iforce2_camfix PRIVATE src types)
target_compile_definitions(iforce2_camfix PRIVATE RE_NO_REPLAY)
target_compile_options(iforce2_camfix PRIVATE -O2 -Wall -Wno-unused-function)
target_link_options(iforce2_camfix PRIVATE -static -static-libgcc -s
    -Wl,--image-base,0x10000000 -Wl,--enable-stdcall-fixup)
