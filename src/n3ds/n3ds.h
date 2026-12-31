// RE_3DS: the Nintendo 3DS build (PICA200 through CitroGX, 400x240 screen). Not original code.
//   n3ds_dev.c   the modern renderer's device side (bgfx_glue/modern_dev.c): modes, the shell's frame buffer, the draws
//   n3ds_gx.cpp  textures and draws in CitroGX's terms; the only file that knows CitroGX
//   n3ds_sys.c   the console: memory, the HOME menu, its on-screen keyboard (not in the build for a computer)
// The same renderer runs on a computer: -DRE_3DS=ON with a Linux toolchain draws with CitroGX's software PICA200.
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { N3DS_WIDTH = 400, N3DS_HEIGHT = 240 };

// The vertices of a draw. Without fog the pair fog, zero is left out.
typedef struct N3dsVert { float x, y, z, s, t; uint8_t color[4]; } N3dsVert;
typedef struct N3dsFogVert { float x, y, z, s, t, fog, zero; uint8_t color[4]; } N3dsFogVert;   // fog: 0 none .. 1 all

typedef struct N3dsState {
    uint64_t state;                        // BGFX_STATE_*
    uint32_t sampler;                      // BGFX_SAMPLER_*
    uint32_t fogColor;                     // r | g << 8 | b << 16
    uint16_t texture;                      // handle of bgfx_create_texture_2d; 0xffff: none
    uint8_t  colorSource, alphaSource;     // 0 vertex, 1 texture, 2 both multiplied
    uint8_t  dropAlpha0, fog;
} N3dsState;

int   n3ds_Start(void);                    // 0: no renderer
void  n3ds_Stop(void);
void n3ds_Settle(void);                    // until the GPU has drawn everything
void n3ds_Pause(int on);                    // n3ds_dev.c: nothing is drawn while the HOME menu has the GPU
int  n3ds_ReadScreen(uint8_t* bgr);         // n3ds_dev.c: Read from any thread
void n3ds_Quit(void);                      // n3ds_dev.c: Stop at the end of the program, from any thread but the drawing one
float n3ds_Depth(void);                    // the 3D slider, 0..1
void  n3ds_Begin(int eyes);                // a new picture, black; 2: one for each eye, if the slider is up
int   n3ds_Drawing(void);                  // between Begin and End: how many eyes
void  n3ds_End(void);                      // to the screen
void  n3ds_Viewport(int x, int y, int w, int h);
void  n3ds_Scissor(int x, int y, int w, int h);
void  n3ds_Projection(const float m[4][4], const float left[4][4]);   // left: with two eyes, the left one's;
                                             // clip space: x, y -w..w (y up), z -w (near) .. 0 (far)
void* n3ds_Vertices(uint32_t count, int fog); // N3dsVert or N3dsFogVert, for n3ds_Draw; NULL: no room
void  n3ds_Draw(const N3dsState* state, const void* verts, uint32_t count);
void  n3ds_DrawShell(const void* pixels, uint32_t w, uint32_t h, uint32_t bpp);   // 16: 565, 32: xRGB; over the viewport
int   n3ds_Read(uint8_t* bgr);             // the picture on screen, 400 x 240, bottom row first

#ifdef __3DS__
int   n3ds_Pump(void);                     // window thread, often: 0 when the system wants the program to end
#endif

#ifdef __cplusplus
}
#endif
