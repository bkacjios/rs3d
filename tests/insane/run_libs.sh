#!/bin/bash
# Builds and runs t_libs.c: run_libs.sh DIR (see the comment there). Needs gcc -m32 and work/bin/rogue_game.exe.
set -e
D=$(cd "$(dirname "$0")/../.." && pwd); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
printf '%s\n' 'cmake_minimum_required(VERSION 3.20)' 'project(t NONE)' "include($D/third_party/libs.cmake)" \
    'string(REPLACE ";" "\n" l "${RE_ZLIB_SOURCES};${RE_JPEG_SOURCES}")' 'file(WRITE ${CMAKE_BINARY_DIR}/list "${l}\n")' > "$T/CMakeLists.txt"
cmake -S "$T" -B "$T/b" > /dev/null
for f in $(cat "$T/b/list"); do
    gcc -m32 -std=gnu89 -w -O2 -include errno.h -include unistd.h -Dfprintf=lib_fprintf -Drewind=lib_rewind -DOS_CODE=0x0b -c "$f" -o "$T/$(basename "$f" .c).o" &
done; wait
printf '%s\n' '#include <stdarg.h>' 'int mf_fprintf(void*, const char*, ...); void mf_rewind(void*);' '#include <stdio.h>' \
    'int lib_fprintf(void* h, const char* f, ...){ char b[512]; va_list a; va_start(a,f); vsnprintf(b,512,f,a); (void)b; extern int mf_vprint(void*,const char*,va_list); va_end(a); va_start(a,f); int r=mf_vprint(h,f,a); va_end(a); return r; }' \
    'void lib_rewind(void* h){ mf_rewind(h); }' \
    'extern int mf_put(void*,const void*,int); int mf_vprint(void* h,const char* f,va_list a){ char b[512]; int n=vsnprintf(b,512,f,a); return mf_put(h,b,n); }' > "$T/glue.c"
gcc -m32 -w -c "$T/glue.c" -o "$T/glue.o"
gcc -m32 -std=gnu23 -no-pie -fno-pie -D_GNU_SOURCE= -include "$D/src/re/prelude.h" -I"$D/tests/insane/win" -O2 -fno-strict-aliasing -fwrapv -march=pentiumpro -mfpmath=387 -w \
    -DRE_ROOT="\"$(dirname "$D")\"" -I"$D/types" -I"$D/src" -I"$D/tests/fett" -I"$T/b/third_party/zlib" -I"$T/b/third_party/jpeg" -g \
    "$D/tests/insane/t_libs.c" "$T"/*.o -o "$T/t_libs" -lm
"$T/t_libs" "$1"
