# The native Linux and Mac program, and the library for Android (tools/android): "rogue_squadron_re": the standalone build with src/linux in place of Windows, over SDL3.
# Included by CMakeLists.txt.

# The game's own code: structures as MSVC lays them out, and the x87 for all calculations, as in the original. The other files
# share structures with system libraries, which have the usual layout.
target_include_directories(rogue_re PRIVATE src/linux/include)
if(RE_64)
    include(cmake/options64.cmake)
    set(host_options "")
    set(game_options "-mms-bitfields;-DRE_GAME_CODE")
else()
    target_compile_options(rogue_re PRIVATE -march=i686 -mfpmath=387)
    set(host_options "-mstackrealign")
    set(game_options "-mms-bitfields;-malign-double")
endif()
foreach(source ${RE_SOURCES})
    if(source MATCHES "/src/(linux|sdl|bgfx_glue|vr)/")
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
if(exe MATCHES "(^|/)none$")   # without the original's data: src/sdl/find_game.c. CMake makes a path of the word.
    set(RE_ORIGINAL_EXE none)
    set(exe "")
    target_compile_definitions(rogue_re PRIVATE RE_NO_ORIGINAL)
endif()
add_custom_command(OUTPUT ${RE_IMAGE}
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tools/make_image.py ${RE_ORIGINAL_EXE}
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${RE_IMAGE} $<IF:$<BOOL:${APPLE}>,macho64,$<IF:$<BOOL:${RE_64}>,elf64,elf>>
    DEPENDS tools/make_image.py tools/image_layout.txt tools/exe_icon.py tools/own_icon.py tools/icon/rs3d.ico ${exe} ${RE_SOURCES} VERBATIM)
set_source_files_properties(${RE_IMAGE} PROPERTIES COMPILE_OPTIONS "-x;assembler")
target_sources(rogue_re PRIVATE ${RE_IMAGE})

include(cmake/sdl.cmake)
if(RE_3DS)
    # src/n3ds on CitroGX's software PICA200. n3ds_gx.cpp without the game's prelude: it is C++.
    get_directory_property(options COMPILE_OPTIONS)
    set_directory_properties(PROPERTIES COMPILE_OPTIONS "")
    enable_language(CXX)
    include(cmake/citrogx.cmake)
    add_subdirectory(third_party/citrogx/host EXCLUDE_FROM_ALL)
    add_library(re_n3ds STATIC src/n3ds/n3ds_gx.cpp)
    target_include_directories(re_n3ds PRIVATE src src/s30/include third_party/bgfx/include)
    target_link_libraries(re_n3ds PUBLIC citrogx_host)
    set_directory_properties(PROPERTIES COMPILE_OPTIONS "${options}")
    target_include_directories(rogue_re BEFORE PRIVATE src/s30/include)
    target_include_directories(rogue_re PRIVATE third_party/bgfx/include)
    add_library(re_bgfx INTERFACE)
    target_link_libraries(re_bgfx INTERFACE re_n3ds stdc++)
else()
include(third_party/bgfx.cmake)
endif()

set_target_properties(rogue_re PROPERTIES OUTPUT_NAME rogue_squadron_re POSITION_INDEPENDENT_CODE OFF)
if(APPLE)
    # nothing: programs there are position independent
elseif(ANDROID)
    set_target_properties(rogue_re PROPERTIES PREFIX lib OUTPUT_NAME main POSITION_INDEPENDENT_CODE ON)
    target_link_options(rogue_re PRIVATE -Wl,-Bsymbolic -Wl,--version-script,${CMAKE_CURRENT_SOURCE_DIR}/tools/android/exports.txt)
    set_property(TARGET rogue_re APPEND PROPERTY LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/android/exports.txt)
elseif(RE_64)
    target_link_options(rogue_re PRIVATE -pie)
else()
    target_compile_options(rogue_re PRIVATE -fno-pie)
    target_link_options(rogue_re PRIVATE -no-pie -static-libgcc -static-libstdc++)
endif()
target_link_libraries(rogue_re PRIVATE re_third_party re_bgfx SDL3::SDL3-static)
if(ANDROID)
    target_link_libraries(rogue_re PRIVATE m dl log android)
elseif(NOT APPLE)
    target_link_libraries(rogue_re PRIVATE m pthread dl)
endif()
if(RE_EDITOR)
    include(cmake/editor.cmake)
    target_link_libraries(rogue_re PRIVATE re_imgui)
endif()

file(GLOB RE_PACK_TOOLS CONFIGURE_DEPENDS tools/exe_icon.py tools/own_icon.py tools/licenses.py tools/icon/* tools/licenses/*)
if(ANDROID)
    set(RE_ANDROID_ICON "" CACHE FILEPATH "a .png for the app's icon; empty: the project's own")
    set(RE_ANDROID_GAME "" CACHE PATH "a folder with the game, packed into the app: for one's own devices only")
    set(RE_APK ${CMAKE_BINARY_DIR}/Rogue_Squadron_3D-${RE_ANDROID_ABI}.apk)
    file(GLOB_RECURSE RE_APK_FILES CONFIGURE_DEPENDS tools/android/*)
    add_custom_command(OUTPUT ${RE_APK}
        COMMAND ${CMAKE_COMMAND} -E env "RE_ANDROID_GAME=${RE_ANDROID_GAME}" $<TARGET_FILE:Python3::Interpreter> ${CMAKE_CURRENT_SOURCE_DIR}/tools/android/make_apk.py ${RE_ANDROID_SDK} ${RE_ANDROID_ABI}
            $<TARGET_FILE:rogue_re> ${CMAKE_STRIP} ${RE_APK} ${RE_ANDROID_ICON}
        DEPENDS rogue_re ${RE_APK_FILES} ${RE_PACK_TOOLS} VERBATIM)
    add_custom_target(apk ALL DEPENDS ${RE_APK})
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
        DEPENDS rogue_re tools/appimage/make_appimage.py tools/appimage/AppRun ${RE_PACK_TOOLS} VERBATIM)
    add_custom_target(appimage ALL DEPENDS ${RE_APPIMAGE_FILE})
endif()
