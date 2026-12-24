#!/usr/bin/env bash
# Draws with the shaders of Android's OpenGL ES (bgfx_shaders.c) on this computer's own driver, without a window.
# run_es_shaders.sh [folder for the program, default build/es_shaders]. Needs libEGL and libGLESv2.
set -eu
cd "$(dirname "$0")/../.."
OUT="${1:-build/es_shaders}"
T=third_party
mkdir -p "$OUT"
defines=(-DBX_CONFIG_DEBUG=1 -DBGFX_CONFIG_RENDERER_OPENGLES=30 -DBGFX_CONFIG_RENDERER_OPENGL=0 -DBGFX_CONFIG_RENDERER_VULKAN=0
         -DBGFX_CONFIG_RENDERER_WEBGPU=0 -DBGFX_CONFIG_VIDEO=0 -D__STDC_FORMAT_MACROS -D__STDC_LIMIT_MACROS -D__STDC_CONSTANT_MACROS)
includes=(-I$T/bgfx/include -I$T/bx/include -I$T/bx/include/compat/linux -I$T/bx/3rdparty -I$T/bimg/include -I$T/bimg/3rdparty
          -I$T/bimg/3rdparty/astc-encoder/include -I$T/bgfx/3rdparty -I$T/bgfx/3rdparty/khronos -iquote $T/bgfx/src)
# as third_party/bgfx.cmake does for Android
mkdir -p "$OUT/bgfx"
patch=$T/patches/bgfx-es-blend.patch
if [ ! "$OUT/bgfx/amalgamated.cpp" -nt $patch ]; then
    cp $T/bgfx/src/renderer_gl.cpp $T/bgfx/src/amalgamated.cpp "$OUT/bgfx/"
    command patch -p1 -s -d "$OUT/bgfx" -i "$PWD/$patch"
    touch "$OUT/bgfx/amalgamated.cpp"
fi
sources=($T/bx/src/amalgamated.cpp $T/bimg/src/image.cpp $T/bimg/src/image_encode_wic.cpp "$OUT/bgfx/amalgamated.cpp" $T/bimg/3rdparty/astc-encoder/source/astcenc_*.cpp)
objects=()
pids=()
for f in "${sources[@]}"; do
    o="$OUT/$(echo "${f#"$OUT/"}" | tr / _).o"
    objects+=("$o")
    if [ ! "$o" -nt "$f" ]; then
        g++ -std=c++20 -w -O1 -fno-exceptions -fno-rtti -msse4.2 "${defines[@]}" "${includes[@]}" -c "$f" -o "$o" 2> /dev/null &
        pids+=($!)
        [ $((${#pids[@]} % 6)) != 0 ] || wait "${pids[@]}"
    fi
done
for p in "${pids[@]}"; do wait "$p"; done
gcc -std=gnu2x -Wall -DTEST_ES "${includes[@]}" -Isrc -c tests/renderer/bgfx_shaders.c -o "$OUT/test.o"
g++ -o "$OUT/es_shaders" "$OUT/test.o" "${objects[@]}" -lEGL -lGLESv2 -lX11 -ldl -lpthread
env -u DISPLAY -u WAYLAND_DISPLAY EGL_PLATFORM=surfaceless timeout 60 "$OUT/es_shaders" es > "$OUT/log.txt" 2>&1 && ok=1 || ok=0
grep '^es' "$OUT/log.txt" || true
if [ $ok = 0 ] || ! grep -q 'per picture yes, RG32F targets yes' "$OUT/log.txt" || grep -iE 'failed to (compile|link)|GL error|assert' "$OUT/log.txt"; then
    echo "bad, see $OUT/log.txt"
    exit 1
fi
