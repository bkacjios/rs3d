# LuaJIT for the scripts of mods (src/craft/ship_script.c): the library re_luajit, without its command-line tools. Included by CMakeLists.txt
# after libs.cmake. The submodule is LuaJIT's branch v2.1; patches/luajit-barebones.patch takes out what opens files, limits the work
# of a text pattern, and keeps a script from hiding from the limit on its time at the top of the stack.
#
# Left out on purpose, as scripts come from others (docs/mods.md):
#  - the libraries io, os, package, debug, ffi and jit are not compiled;
#  - the compiler (JIT): its code does not look at the limit that stops a script which never ends, and it writes machine code at run
#    time, which virus scanners and some systems do not like. LuaJIT's interpreter runs everything.
re_patched_library(luajit luajit-barebones.patch RE_LUAJIT_DIR)
set(lj_src ${RE_LUAJIT_DIR}/src)
set(lj_out ${CMAKE_BINARY_DIR}/third_party/luajit-gen)
file(MAKE_DIRECTORY ${lj_out})
set(lj_defs -DLUAJIT_DISABLE_JIT -DLUAJIT_DISABLE_FFI -DLUAJIT_DISABLE_BUFFER -DLUAJIT_DISABLE_PROFILE)

# ---- what the target is, as LuaJIT's Makefile finds it out ----
separate_arguments(lj_flags NATIVE_COMMAND "${CMAKE_C_FLAGS}")
if(CMAKE_C_COMPILER_TARGET)
    list(APPEND lj_flags --target=${CMAKE_C_COMPILER_TARGET})
endif()
foreach(arch ${CMAKE_OSX_ARCHITECTURES})
    list(APPEND lj_flags -arch ${arch})
endforeach()
execute_process(COMMAND ${CMAKE_C_COMPILER} ${lj_flags} ${lj_defs} -E -dM ${lj_src}/lj_arch.h
    OUTPUT_VARIABLE lj_arch COMMAND_ERROR_IS_FATAL ANY)
set(lj_target "")
foreach(name X64 X86 ARM ARM64)
    if(lj_arch MATCHES "define LJ_TARGET_${name} ")
        string(TOLOWER ${name} lj_target)
        break()
    endif()
endforeach()
if(NOT lj_target)
    message(FATAL_ERROR "third_party/luajit.cmake does not know this processor")
endif()
set(lj_dasm "")
set(lj_host_defs ${lj_defs} -DLUAJIT_TARGET=LUAJIT_ARCH_${lj_target})
macro(lj_if name value)     # flags for the assembler, then definitions for the program that writes the tables
    if(lj_arch MATCHES "define ${name} ${value}[\r\n]")
        set(lj_yes TRUE)
    else()
        set(lj_yes FALSE)
    endif()
endmacro()
lj_if(LJ_LE 1)
list(APPEND lj_dasm -D $<IF:$<BOOL:${lj_yes}>,ENDIAN_LE,ENDIAN_BE>)
lj_if(LJ_ARCH_BITS 64)
set(lj_64 ${lj_yes})
if(lj_64)
    list(APPEND lj_dasm -D P64)
endif()
lj_if(LJ_DUALNUM 1)
if(lj_yes)
    list(APPEND lj_dasm -D DUALNUM)
endif()
lj_if(LJ_ARCH_HASFPU 1)
if(lj_yes)
    list(APPEND lj_dasm -D FPU)
    list(APPEND lj_host_defs -DLJ_ARCH_HASFPU=1)
else()
    list(APPEND lj_host_defs -DLJ_ARCH_HASFPU=0)
endif()
lj_if(LJ_ABI_SOFTFP 1)
if(lj_yes)
    list(APPEND lj_host_defs -DLJ_ABI_SOFTFP=1)
else()
    list(APPEND lj_dasm -D HFABI)
    list(APPEND lj_host_defs -DLJ_ABI_SOFTFP=0)
endif()
lj_if(LJ_NO_UNWIND 1)
if(lj_yes)
    list(APPEND lj_dasm -D NO_UNWIND)
    list(APPEND lj_host_defs -DLUAJIT_NO_UNWIND)
endif()
foreach(name LJ_ABI_PAUTH LJ_ABI_BRANCH_TRACK LJ_ABI_SHADOW_STACK)
    lj_if(${name} 1)
    if(lj_yes)
        string(REPLACE LJ_ABI_ "" short ${name})
        list(APPEND lj_dasm -D ${short})
        list(APPEND lj_host_defs -D${name}=1)
    endif()
endforeach()
string(REGEX MATCH "define LJ_ARCH_VERSION ([0-9]+)" lj_yes "${lj_arch}")
list(APPEND lj_dasm -D VER=${CMAKE_MATCH_1})
if(WIN32)
    list(APPEND lj_dasm -D WIN)
endif()
set(lj_dasc vm_${lj_target})
lj_if(LJ_FR2 1)
if(lj_target STREQUAL "x64" AND NOT lj_yes)
    set(lj_dasc vm_x86)
endif()

# ---- the two programs that run during the build ----
# They have to have pointers of the target's size. Where this computer can run what is built, the target's compiler makes them.
if((WIN32 AND CMAKE_HOST_WIN32) OR
   (CMAKE_HOST_SYSTEM_NAME STREQUAL CMAKE_SYSTEM_NAME AND NOT ANDROID AND lj_target MATCHES "^x(86|64)$" AND CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "86|AMD64") OR
   (APPLE AND CMAKE_HOST_APPLE) OR
   (CMAKE_HOST_SYSTEM_NAME STREQUAL CMAKE_SYSTEM_NAME AND CMAKE_HOST_SYSTEM_PROCESSOR STREQUAL CMAKE_SYSTEM_PROCESSOR))
    set(lj_cc ${CMAKE_C_COMPILER} ${lj_flags})
else()
    find_program(RE_HOST_CC NAMES cc gcc clang DOC "a compiler for programs that run on this computer, for LuaJIT's tables" NO_CMAKE_FIND_ROOT_PATH)
    if(NOT RE_HOST_CC)
        message(FATAL_ERROR "LuaJIT needs a compiler for this computer too: set RE_HOST_CC")
    endif()
    set(lj_cc ${RE_HOST_CC})
    if(NOT lj_64)
        list(APPEND lj_cc -m32)
    endif()
endif()
if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL CMAKE_SYSTEM_NAME)
    if(WIN32)
        list(APPEND lj_host_defs -DLUAJIT_OS=LUAJIT_OS_WINDOWS -malign-double)
    elseif(APPLE)
        list(APPEND lj_host_defs -DLUAJIT_OS=LUAJIT_OS_OSX)
    elseif(NINTENDO_3DS)
        list(APPEND lj_host_defs -DLUAJIT_OS=LUAJIT_OS_OTHER)
    else()
        list(APPEND lj_host_defs -DLUAJIT_OS=LUAJIT_OS_LINUX)
    endif()
endif()
set(lj_exe "")
if(CMAKE_HOST_WIN32)
    set(lj_exe .exe)
    set(lj_link -static)        # needs no DLL of the compiler's
    set(lj_link_m "")
else()
    set(lj_link "")
    set(lj_link_m -lm)
endif()
set(minilua ${lj_out}/minilua${lj_exe})
set(buildvm ${lj_out}/buildvm${lj_exe})
file(WRITE ${lj_out}/relver.txt "1795877850\n")     # the time of the submodule's commit: LuaJIT's version number
file(GLOB lj_host_files ${lj_src}/host/*.c ${lj_src}/host/*.h ${lj_src}/*.h ${RE_LUAJIT_DIR}/dynasm/*)

add_custom_command(OUTPUT ${minilua}
    COMMAND ${lj_cc} -O1 -w ${lj_link} -o ${minilua} ${lj_src}/host/minilua.c ${lj_link_m}
    DEPENDS ${lj_src}/host/minilua.c VERBATIM)
add_custom_command(OUTPUT ${lj_out}/luajit.h
    COMMAND ${minilua} ${lj_src}/host/genversion.lua ${lj_src}/luajit_rolling.h ${lj_out}/relver.txt ${lj_out}/luajit.h
    COMMAND ${CMAKE_COMMAND} -E touch ${lj_out}/luajit.h
    DEPENDS ${minilua} ${lj_src}/luajit_rolling.h ${lj_src}/host/genversion.lua VERBATIM)
add_custom_command(OUTPUT ${lj_out}/buildvm_arch.h
    COMMAND ${minilua} ${RE_LUAJIT_DIR}/dynasm/dynasm.lua ${lj_dasm} -o ${lj_out}/buildvm_arch.h ${lj_src}/${lj_dasc}.dasc
    DEPENDS ${minilua} ${lj_src}/${lj_dasc}.dasc ${lj_host_files} VERBATIM COMMAND_EXPAND_LISTS)
add_custom_command(OUTPUT ${buildvm}
    COMMAND ${lj_cc} -O1 -w ${lj_link} ${lj_host_defs} -I${lj_out} -I${lj_src} -I${lj_src}/host -o ${buildvm} ${lj_src}/host/buildvm.c
        ${lj_src}/host/buildvm_asm.c ${lj_src}/host/buildvm_peobj.c ${lj_src}/host/buildvm_lib.c ${lj_src}/host/buildvm_fold.c
    DEPENDS ${lj_out}/buildvm_arch.h ${lj_out}/luajit.h ${lj_host_files} VERBATIM)

# ---- its tables, the interpreter, the library ----
set(lj_libs ${lj_src}/lib_base.c ${lj_src}/lib_math.c ${lj_src}/lib_bit.c ${lj_src}/lib_string.c ${lj_src}/lib_table.c)
set(lj_gen ${lj_out}/luajit.h)
foreach(table bcdef ffdef libdef recdef)
    add_custom_command(OUTPUT ${lj_out}/lj_${table}.h
        COMMAND ${buildvm} -m ${table} -o ${lj_out}/lj_${table}.h ${lj_libs} DEPENDS ${buildvm} ${lj_libs} VERBATIM)
    list(APPEND lj_gen ${lj_out}/lj_${table}.h)
endforeach()
if(WIN32)
    set(lj_vm ${lj_out}/lj_vm.o)
    set(lj_vm_mode peobj)
else()
    set(lj_vm ${lj_out}/lj_vm.S)
    set(lj_vm_mode elfasm)
    if(APPLE)
        set(lj_vm_mode machasm)
    endif()
    enable_language(ASM)
endif()
add_custom_command(OUTPUT ${lj_vm} COMMAND ${buildvm} -m ${lj_vm_mode} -o ${lj_vm} DEPENDS ${buildvm} VERBATIM)

set(lj_core assert gc err char bc obj buf str tab func udata meta debug prng state dispatch vmevent vmmath strscan strfmt strfmt_num
    serialize api lex parse bcread bcwrite load lib alloc)
list(TRANSFORM lj_core REPLACE "(.+)" "${lj_src}/lj_\\1.c")
add_library(re_luajit STATIC ${lj_core} ${lj_libs} ${lj_src}/lib_aux.c ${lj_vm} ${lj_gen})
if(WIN32)
    set_source_files_properties(${lj_vm} PROPERTIES EXTERNAL_OBJECT ON GENERATED ON)
endif()
set_target_properties(re_luajit PROPERTIES COMPILE_OPTIONS "" C_STANDARD 11 POSITION_INDEPENDENT_CODE ON)     # not the game's options
target_compile_options(re_luajit PRIVATE -w -O2 -fomit-frame-pointer $<$<COMPILE_LANGUAGE:C>:-funwind-tables>)
target_compile_definitions(re_luajit PRIVATE LUAJIT_DISABLE_JIT LUAJIT_DISABLE_FFI LUAJIT_DISABLE_BUFFER LUAJIT_DISABLE_PROFILE)
if(lj_target STREQUAL "x86")
    # the game's stack may be aligned to 4 only
    target_compile_options(re_luajit PRIVATE -march=i686 -msse -msse2 -mfpmath=sse $<$<COMPILE_LANGUAGE:C>:-mstackrealign>)
endif()
if(NINTENDO_3DS)                    # no mmap, no /dev/urandom
    target_compile_definitions(re_luajit PRIVATE LUAJIT_USE_SYSMALLOC LUAJIT_SECURITY_PRNG=0)
endif()
if(NOT WIN32)
    target_compile_definitions(re_luajit PRIVATE _FILE_OFFSET_BITS=64 _LARGEFILE_SOURCE)
    target_compile_options(re_luajit PRIVATE -fno-stack-protector)
    if(lj_target STREQUAL "x64")       # errors go through the compiler's unwind tables: the only way there, as in LuaJIT's Makefile
        target_compile_definitions(re_luajit PRIVATE LUAJIT_UNWIND_EXTERNAL)
    endif()
endif()
target_include_directories(re_luajit PRIVATE ${lj_out} ${lj_src})
set(RE_LUAJIT_INCLUDE ${lj_src})
