#!/usr/bin/env bash
# Draws with the RE_MODERN_RENDERER shaders, then with the whole driver, on every API and compares pixels: run_bgfx_shaders.sh <build dir>, a build with
# -DRE_STANDALONE=ON -DRE_MODERN_RENDERER=ON. Opens no visible window.
set -u
cmake --build "${1:?build directory}" --target bgfx_shaders modern_driver > /dev/null || exit 1
export WINEDEBUG=-all
bad=0
for api in dx11 dx12 gl vk; do
    timeout 60 wine "$1/bgfx_shaders.exe" $api || bad=1
done
for api in d3d11 d3d12 opengl vulkan; do
    timeout 60 wine "$1/modern_driver.exe" $api || bad=1
done
exit $bad
