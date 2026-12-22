# The PocketGo S30 program "rogue_squadron_re" (RE_S30, -DCMAKE_TOOLCHAIN_FILE=cmake/armv7-s30.cmake): the native Linux build
# (src/linux, src/sdl) on ARMv7 with Alpine's musl, and src/s30 in place of bgfx: OpenGL ES 2 on the screen's KMS device.
# Included by CMakeLists.txt.

# The game's own code: structures as MSVC lays them out (clang has -mms-bitfields on ARM too; doubles are 8-aligned on ARM as
# on MSVC), and char signed as on MSVC. The other files share structures with system libraries, which have the usual layout.
target_include_directories(rogue_re PRIVATE src/s30/include ${CMAKE_CURRENT_SOURCE_DIR}/third_party/bgfx/include
    src/linux/include)
foreach(source ${RE_SOURCES})
    if(source MATCHES "/src/(linux|sdl|s30)/")
        set_source_files_properties(${source} PROPERTIES
            COMPILE_DEFINITIONS "_GNU_SOURCE;_FILE_OFFSET_BITS=64;_TIME_BITS=64")
    else()
        set_source_files_properties(${source} PROPERTIES COMPILE_OPTIONS "-mms-bitfields")
    endif()
endforeach()
# -fwrapv-pointer: the game's code relies on pointers wrapping (re_bsearch over a table of 0xcd bytes ends that way);
# clang otherwise drops such comparisons.
target_compile_options(rogue_re PRIVATE -fsigned-char -fwrapv-pointer -fno-delete-null-pointer-checks
    -Wno-unknown-attributes -Wno-ignored-attributes)
target_compile_options(re_third_party PRIVATE -fsigned-char)
target_compile_definitions(re_third_party PRIVATE fopen=re_fopen)   # gzopen gets Windows paths

enable_language(ASM)
set(RE_IMAGE ${CMAKE_BINARY_DIR}/re_image.S)
add_custom_command(OUTPUT ${RE_IMAGE}
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_image.py ${RE_ORIGINAL_EXE}
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${RE_IMAGE} elf
    DEPENDS tools/make_image.py tools/exe_icon.py ${RE_ORIGINAL_EXE} ${RE_SOURCES} VERBATIM)
set_source_files_properties(${RE_IMAGE} PROPERTIES COMPILE_OPTIONS "-x;assembler")
target_sources(rogue_re PRIVATE ${RE_IMAGE})

# SDL3 for events, the gamepad (evdev) and sound (ALSA, loaded at run time); no video of its own.
foreach(off SDL_X11 SDL_WAYLAND SDL_KMSDRM SDL_OPENGL SDL_OPENGLES SDL_VULKAN SDL_GPU SDL_RENDER_GPU SDL_PULSEAUDIO
            SDL_PIPEWIRE SDL_JACK SDL_SNDIO SDL_DBUS SDL_IBUS SDL_LIBUDEV SDL_HIDAPI SDL_CAMERA SDL_DIALOG SDL_TRAY
            SDL_OFFSCREEN SDL_RENDER SDL_LIBURING SDL_DISKAUDIO SDL_DUMMYCAMERA)
    set(${off} OFF CACHE BOOL "" FORCE)
endforeach()
set(SDL_UNIX_CONSOLE_BUILD ON CACHE BOOL "" FORCE)
set(SDL_ALSA ON CACHE BOOL "" FORCE)
set(SDL_ALSA_SHARED ON CACHE BOOL "" FORCE)
set(SDL_DUMMYVIDEO ON CACHE BOOL "" FORCE)
include(cmake/sdl.cmake)

find_library(RE_EGL EGL REQUIRED)
find_library(RE_GLES GLESv2 REQUIRED)
find_library(RE_GBM gbm REQUIRED)
find_library(RE_DRM drm REQUIRED)
target_include_directories(rogue_re PRIVATE ${CMAKE_SYSROOT}/usr/include/libdrm)

set_target_properties(rogue_re PROPERTIES OUTPUT_NAME rogue_squadron_re POSITION_INDEPENDENT_CODE OFF)
target_compile_options(rogue_re PRIVATE -fno-pie)
target_link_options(rogue_re PRIVATE -no-pie)
target_link_libraries(rogue_re PRIVATE re_third_party SDL3::SDL3-static ${RE_EGL} ${RE_GLES} ${RE_GBM} ${RE_DRM} m pthread dl)
