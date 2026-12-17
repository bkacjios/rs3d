# The native Linux program "rogue_squadron_re": the standalone build with src/linux in place of Windows, over SDL3.
# Included by CMakeLists.txt.
if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/third_party/SDL/CMakeLists.txt)
    message(FATAL_ERROR "third_party/SDL is empty: run `git submodule update --init`")
endif()

# The game's own code: structures as MSVC lays them out, and the x87 for all calculations, as in the original. The other files
# share structures with system libraries, which have the usual layout.
target_include_directories(rogue_re PRIVATE src/linux/include)
target_compile_options(rogue_re PRIVATE -march=i686 -mfpmath=387)
foreach(source ${RE_SOURCES})
    if(source MATCHES "/src/(linux|bgfx_glue)/")
        set_source_files_properties(${source} PROPERTIES COMPILE_OPTIONS "-mstackrealign"
            COMPILE_DEFINITIONS "_GNU_SOURCE;_FILE_OFFSET_BITS=64;_TIME_BITS=64")
    else()
        set_source_files_properties(${source} PROPERTIES COMPILE_OPTIONS "-mms-bitfields;-malign-double")
    endif()
endforeach()
target_compile_definitions(re_third_party PRIVATE fopen=re_fopen)   # gzopen gets Windows paths

enable_language(ASM)
set(RE_IMAGE ${CMAKE_BINARY_DIR}/re_image.S)
add_custom_command(OUTPUT ${RE_IMAGE}
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_image.py ${RE_ORIGINAL_EXE}
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${RE_IMAGE} elf
    DEPENDS tools/make_image.py ${RE_ORIGINAL_EXE} ${RE_SOURCES} VERBATIM)
set_source_files_properties(${RE_IMAGE} PROPERTIES COMPILE_OPTIONS "-x;assembler")
target_sources(rogue_re PRIVATE ${RE_IMAGE})

set(SDL_SHARED OFF)
set(SDL_STATIC ON)
set(SDL_TEST_LIBRARY OFF)
set(SDL_INSTALL OFF)
get_directory_property(options COMPILE_OPTIONS)      # without the game's: the prelude disturbs SDL's own set-up
set_directory_properties(PROPERTIES COMPILE_OPTIONS "")
add_subdirectory(third_party/SDL EXCLUDE_FROM_ALL)
set_directory_properties(PROPERTIES COMPILE_OPTIONS "${options}")
include(third_party/bgfx.cmake)

set_target_properties(rogue_re PROPERTIES OUTPUT_NAME rogue_squadron_re POSITION_INDEPENDENT_CODE OFF)
target_compile_options(rogue_re PRIVATE -fno-pie)
target_link_options(rogue_re PRIVATE -no-pie -static-libgcc -static-libstdc++)
target_link_libraries(rogue_re PRIVATE re_third_party re_bgfx SDL3::SDL3-static m pthread dl)
