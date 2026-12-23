# The native Linux and Mac program "rogue_squadron_re": the standalone build with src/linux in place of Windows, over SDL3.
# Included by CMakeLists.txt.

# The game's own code: structures as MSVC lays them out, and the x87 for all calculations, as in the original. The other files
# share structures with system libraries, which have the usual layout.
target_include_directories(rogue_re PRIVATE src/linux/include)
if(RE_64)
    # As the 32-bit builds: char is signed, long double is what MSVC has (double), and pointers may wrap and point to 0.
    # A multiplication and an addition stay two operations (-ffp-contract).
    if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "arm64|aarch64")   # on a Mac long double is that already
        target_compile_options(rogue_re PRIVATE -mlong-double-64)
    endif()
    target_compile_options(rogue_re PRIVATE -fPIE -fms-extensions -ffp-contract=off -fsigned-char
        -fno-delete-null-pointer-checks $<$<C_COMPILER_ID:Clang,AppleClang>:-Wno-unknown-attributes> -Wno-ignored-attributes -Wno-attributes)
    include(CheckCCompilerFlag)   # where it is unknown, -fwrapv is for pointers too
    check_c_compiler_flag(-fwrapv-pointer RE_HAS_WRAPV_POINTER)
    if(RE_HAS_WRAPV_POINTER)
        target_compile_options(rogue_re PRIVATE -fwrapv-pointer)
    endif()
    set_source_files_properties(src/re/libs64.c PROPERTIES INCLUDE_DIRECTORIES ${RE_JPEG_DIR})
    target_compile_definitions(re_third_party PRIVATE RE_64)
    set(host_options "")
    set(game_options "-mms-bitfields;-DRE_GAME_CODE")
else()
    target_compile_options(rogue_re PRIVATE -march=i686 -mfpmath=387)
    set(host_options "-mstackrealign")
    set(game_options "-mms-bitfields;-malign-double")
endif()
foreach(source ${RE_SOURCES})
    if(source MATCHES "/src/(linux|sdl|bgfx_glue)/")
        set_source_files_properties(${source} PROPERTIES COMPILE_OPTIONS "${host_options}"
            COMPILE_DEFINITIONS "_GNU_SOURCE;_FILE_OFFSET_BITS=64;_TIME_BITS=64")
    else()
        set_source_files_properties(${source} PROPERTIES COMPILE_OPTIONS "${game_options}")
    endif()
endforeach()
target_compile_definitions(re_third_party PRIVATE fopen=re_fopen)   # gzopen gets Windows paths

enable_language(ASM)
set(RE_IMAGE ${CMAKE_BINARY_DIR}/re_image.S)
set(exe ${RE_ORIGINAL_EXE})
if(exe MATCHES "(^|/)none$")   # without the game's data: only to see whether it compiles. CMake makes a path of the word.
    set(RE_ORIGINAL_EXE none)
    set(exe "")
endif()
add_custom_command(OUTPUT ${RE_IMAGE}
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_image.py ${RE_ORIGINAL_EXE}
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${RE_IMAGE} $<IF:$<BOOL:${APPLE}>,macho64,$<IF:$<BOOL:${RE_64}>,elf64,elf>>
    DEPENDS tools/make_image.py tools/exe_icon.py ${exe} ${RE_SOURCES} VERBATIM)
set_source_files_properties(${RE_IMAGE} PROPERTIES COMPILE_OPTIONS "-x;assembler")
target_sources(rogue_re PRIVATE ${RE_IMAGE})

include(cmake/sdl.cmake)
include(third_party/bgfx.cmake)

set_target_properties(rogue_re PROPERTIES OUTPUT_NAME rogue_squadron_re POSITION_INDEPENDENT_CODE OFF)
if(APPLE)
    # nothing: programs there are position independent
elseif(RE_64)
    target_link_options(rogue_re PRIVATE -pie)
else()
    target_compile_options(rogue_re PRIVATE -fno-pie)
    target_link_options(rogue_re PRIVATE -no-pie -static-libgcc -static-libstdc++)
endif()
target_link_libraries(rogue_re PRIVATE re_third_party re_bgfx SDL3::SDL3-static)
if(NOT APPLE)
    target_link_libraries(rogue_re PRIVATE m pthread dl)
endif()
if(RE_EDITOR)
    include(cmake/editor.cmake)
    target_link_libraries(rogue_re PRIVATE re_imgui)
endif()

# One file for other computers, such as the Steam Deck: tools/appimage.
if(RE_APPIMAGE)
    target_compile_definitions(rogue_re PRIVATE RE_APPIMAGE)
    # no marks that only glibc 2.42 and later know
    include(CheckLinkerFlag)
    foreach(flag --no-gnu-tls-tag --no-gnu2-tls-tag)
        string(MAKE_C_IDENTIFIER "RE_LD${flag}" has)
        check_linker_flag(C "-Wl,${flag}" ${has})
        if(${has})
            target_link_options(rogue_re PRIVATE "-Wl,${flag}")
        endif()
    endforeach()
    set(arch i686)
    if(RE_64)
        set(arch x86_64)
    endif()
    # the program that opens the AppImage is a 64-bit one for both
    set(RE_APPIMAGE_RUNTIME ${CMAKE_BINARY_DIR}/appimage-runtime-x86_64)
    file(DOWNLOAD https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64 ${RE_APPIMAGE_RUNTIME}
        EXPECTED_HASH SHA256=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d)
    set(RE_APPIMAGE_FILE "${CMAKE_BINARY_DIR}/Rogue_Squadron_3D-${arch}.AppImage")
    add_custom_command(OUTPUT ${RE_APPIMAGE_FILE}
        COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tools/appimage/make_appimage.py $<TARGET_FILE:rogue_re>
            ${RE_ORIGINAL_EXE} "${RE_APPIMAGE_GAME_DIR}" ${RE_APPIMAGE_RUNTIME} ${RE_APPIMAGE_FILE}
        DEPENDS rogue_re tools/appimage/make_appimage.py tools/appimage/AppRun tools/exe_icon.py VERBATIM)
    add_custom_target(appimage ALL DEPENDS ${RE_APPIMAGE_FILE})
endif()
