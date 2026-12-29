# zlib 1.0.9 and libjpeg 6b, the versions linked into the game. The submodules hold the untouched releases; this copies
# them into the build directory and applies the changes the INSANE engine made to them (patches/). Defines
# RE_ZLIB_DIR and RE_JPEG_DIR, the patched sources. Used by the RE_STANDALONE build and by tests/insane/run_libs.sh.
find_program(RE_PATCH patch REQUIRED)

function(re_patched_library name patchfile out)
    set(src ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/${name})
    set(patch ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/patches/${patchfile})
    set(dst ${CMAKE_BINARY_DIR}/third_party/${name})
    if(NOT EXISTS ${src}/README)
        message(FATAL_ERROR "third_party/${name} is empty: run `git submodule update --init`")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${patch})
    # redo the copy only when the sources or the patch changed, so that a reconfigure does not rebuild them
    file(GLOB files LIST_DIRECTORIES false ${src}/*.c ${src}/*.h ${src}/src/*)
    set(stamp "")
    foreach(f ${files} ${patch})
        file(SHA256 ${f} h)
        string(APPEND stamp ${h})
    endforeach()
    string(SHA256 stamp "${stamp}")
    set(old "")
    if(EXISTS ${dst}.stamp)
        file(READ ${dst}.stamp old)
    endif()
    if(NOT old STREQUAL stamp)
        file(REMOVE_RECURSE ${dst})
        file(COPY ${src}/ DESTINATION ${dst} PATTERN .git EXCLUDE)
        execute_process(COMMAND ${RE_PATCH} -p1 -s -i ${patch} WORKING_DIRECTORY ${dst} COMMAND_ERROR_IS_FATAL ANY)
        file(WRITE ${dst}.stamp ${stamp})
    endif()
    set(${out} ${dst} PARENT_SCOPE)
endfunction()

re_patched_library(zlib zlib-1.0.9-insane.patch RE_ZLIB_DIR)
re_patched_library(jpeg jpeg-6b-insane.patch RE_JPEG_DIR)

set(RE_ZLIB_SOURCES adler32 crc32 deflate gzio infblock infcodes inffast inflate inftrees infutil trees zutil)
list(TRANSFORM RE_ZLIB_SOURCES REPLACE "(.+)" "${RE_ZLIB_DIR}/\\1.c")
set(RE_JPEG_SOURCES jcomapi jutils jerror jmemmgr jmemnobs jdapimin jdapistd jdatasrc jdmaster jdinput jdmarker jdhuff
    jdphuff jdmainct jdcoefct jdpostct jddctmgr jidctfst jidctflt jidctint jidctred jdsample jdcolor jquant1 jquant2
    jdmerge)
list(TRANSFORM RE_JPEG_SOURCES REPLACE "(.+)" "${RE_JPEG_DIR}/\\1.c")
