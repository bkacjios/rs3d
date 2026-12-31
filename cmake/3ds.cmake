# The Nintendo 3DS program "rogue_squadron.3dsx" (RE_3DS, -DCMAKE_TOOLCHAIN_FILE=cmake/armv6-3ds.cmake): src/linux and src/sdl over
# libctru and SDL3, and src/n3ds with CitroGX in place of bgfx. Included by CMakeLists.txt.

# int32_t is a long in this C library and an int everywhere in the game: the same size, another name to the compiler.
set(names -U__INT32_TYPE__ -D__INT32_TYPE__=int -U__UINT32_TYPE__ "-D__UINT32_TYPE__=unsigned int")
target_include_directories(rogue_re PRIVATE src/s30/include third_party/bgfx/include src/linux/include)
foreach(source ${RE_SOURCES})
    if(source MATCHES "/src/(linux|sdl)/|/n3ds_debug\\.c$")
        set_source_files_properties(${source} PROPERTIES COMPILE_DEFINITIONS "_GNU_SOURCE")
    elseif(NOT source MATCHES "/n3ds_(sys|debug)\\.c$")   # its structures are libctru's: short enums
        set_source_files_properties(${source} PROPERTIES COMPILE_OPTIONS "-fno-short-enums")
    endif()
endforeach()
target_compile_options(rogue_re PRIVATE ${names} -O2 -fsigned-char -fwrapv-pointer -fno-delete-null-pointer-checks -Wno-attributes)
target_compile_options(re_third_party PRIVATE -O2 -fsigned-char)
target_compile_definitions(re_third_party PRIVATE fopen=re_fopen)   # gzopen gets Windows paths

enable_language(ASM)
set(RE_IMAGE ${CMAKE_BINARY_DIR}/re_image.S)
set(exe ${RE_ORIGINAL_EXE})
if(exe MATCHES "(^|/)none$")               # without the original's data: src/sdl/find_game.c. CMake makes a path of the word.
    set(RE_ORIGINAL_EXE none)
    set(exe "")
    target_compile_definitions(rogue_re PRIVATE RE_NO_ORIGINAL)
endif()
add_custom_command(OUTPUT ${RE_IMAGE}
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_image.py ${RE_ORIGINAL_EXE} ${CMAKE_CURRENT_SOURCE_DIR}/src ${RE_IMAGE} elf
    DEPENDS tools/make_image.py tools/image_layout.txt tools/exe_icon.py tools/own_icon.py tools/icon/rs3d.ico ${exe} ${RE_SOURCES} VERBATIM)
set_source_files_properties(${RE_IMAGE} PROPERTIES COMPILE_OPTIONS "-x;assembler")
target_sources(rogue_re PRIVATE ${RE_IMAGE})

# SDL3 for events, the buttons and sound; the screen is CitroGX's.
foreach(off SDL_RENDER SDL_GPU SDL_CAMERA SDL_DIALOG SDL_TRAY SDL_OFFSCREEN SDL_DISKAUDIO SDL_DUMMYCAMERA)
    set(${off} OFF CACHE BOOL "" FORCE)
endforeach()
set(SDL_DUMMYVIDEO ON CACHE BOOL "" FORCE)
include(cmake/sdl.cmake)

get_directory_property(options COMPILE_OPTIONS)    # C++ without the game's prelude
set_directory_properties(PROPERTIES COMPILE_OPTIONS "")
enable_language(CXX)
set(CITROGX_EXAMPLE OFF CACHE BOOL "" FORCE)
include(cmake/citrogx.cmake)
add_subdirectory(third_party/citrogx EXCLUDE_FROM_ALL)
add_library(re_n3ds STATIC src/n3ds/n3ds_gx.cpp)
target_compile_options(re_n3ds PRIVATE -O2)
target_include_directories(re_n3ds PRIVATE src src/s30/include third_party/bgfx/include)
target_link_libraries(re_n3ds PUBLIC CitroGX::CitroGX)
set_directory_properties(PROPERTIES COMPILE_OPTIONS "${options}")

set_target_properties(rogue_re PROPERTIES OUTPUT_NAME rogue_squadron SUFFIX .elf)
target_link_options(rogue_re PRIVATE -Wl,--no-warn-mismatch -Wl,--no-enum-size-warning)
if(RE_3DS_DEBUG)
    target_link_options(rogue_re PRIVATE -Wl,--wrap=fread)
endif()
target_link_libraries(rogue_re PRIVATE re_third_party re_n3ds SDL3::SDL3-static ctru m stdc++)
find_program(RSVG_CONVERT rsvg-convert REQUIRED)
set(icon ${CMAKE_BINARY_DIR}/icon.png)
add_custom_command(OUTPUT ${icon} COMMAND ${RSVG_CONVERT} -w 48 -h 48 -o ${icon} ${CMAKE_CURRENT_SOURCE_DIR}/tools/icon/rs3d.svg
    DEPENDS tools/icon/rs3d.svg VERBATIM)
ctr_generate_smdh(rogue_squadron.smdh NAME "Rogue Squadron 3D" DESCRIPTION "Star Wars: Rogue Squadron 3D" AUTHOR "rs3d" ICON ${icon})
ctr_create_3dsx(rogue_re OUTPUT rogue_squadron.3dsx SMDH rogue_squadron.smdh)

# The same program for the HOME menu, rogue_squadron.cia, with makerom (-DMAKEROM=) if it is there.
# tools/3ds/banner.bnr is the icon, 120 x 120 at 68, 4 of 256 x 128, and half a second of silence, made with bannertool.
find_program(MAKEROM makerom)
if(MAKEROM)
    set(rsf ${CMAKE_CURRENT_SOURCE_DIR}/tools/3ds/cia.rsf)
    if(RE_3DS_DEBUG)                               # it may use the network and install its own CIA
        file(READ ${rsf} text)
        string(REPLACE "   - ptm:u\n" "   - ptm:u\n   - soc:U\n   - am:net\n" text "${text}")
        string(REPLACE "  Dependency:\n" "  Dependency:\n    am: 0x0004013000001502\n    nwm: 0x0004013000002d02\n    socket: 0x0004013000002e02\n" text "${text}")
        set(rsf ${CMAKE_BINARY_DIR}/debug.rsf)
        file(WRITE ${rsf} "${text}")
    endif()
    set(banner ${CMAKE_CURRENT_SOURCE_DIR}/tools/3ds/banner.bnr)
    add_custom_command(OUTPUT rogue_squadron.cia
        COMMAND ${CMAKE_STRIP} -o cia.elf $<TARGET_FILE:rogue_re>
        COMMAND ${MAKEROM} -f cia -target t -exefslogo -o rogue_squadron.cia -elf cia.elf -rsf ${rsf} -icon rogue_squadron.smdh -banner ${banner}
        DEPENDS rogue_re ${banner} rogue_squadron.smdh ${rsf} VERBATIM)
    add_custom_target(cia ALL DEPENDS rogue_squadron.cia)
endif()
