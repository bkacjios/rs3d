// RE_S30: the part of bgfx's C interface that modern_exec.c and modern_tex.c use, on OpenGL ES 2 (src/s30/s30_dev.c). The
// states and samplers are bgfx's own defines; textures are GL textures behind bgfx-like handles. Render thread only.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <bgfx/defines.h>

typedef struct bgfx_texture_handle_s { uint16_t idx; } bgfx_texture_handle_t;
typedef struct bgfx_memory_s { uint8_t* data; uint32_t size; } bgfx_memory_t;
typedef enum bgfx_texture_format { BGFX_TEXTURE_FORMAT_RGBA8 = 0 } bgfx_texture_format_t;

// Freed by the bgfx_update_texture_2d that takes it, as in bgfx.
const bgfx_memory_t* bgfx_alloc(uint32_t size);
bgfx_texture_handle_t bgfx_create_texture_2d(uint16_t width, uint16_t height, bool hasMips, uint16_t numLayers,
                                             bgfx_texture_format_t format, uint64_t flags, const bgfx_memory_t* mem,
                                             uint64_t external);
void bgfx_update_texture_2d(bgfx_texture_handle_t handle, uint16_t layer, uint8_t mip, uint16_t x, uint16_t y, uint16_t width,
                            uint16_t height, const bgfx_memory_t* mem, uint16_t pitch);
void bgfx_destroy_texture(bgfx_texture_handle_t handle);
