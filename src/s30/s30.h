// RE_S30: the PocketGo S30 build (Allwinner A33, Mali-400 with OpenGL ES 2, 480x320 screen). Not original code.
//   s30_kms.c  the screen: KMS, GBM, EGL; pictures turned onto the portrait panel
//   s30_dev.c  the modern renderer's device side (bgfx_glue/modern_dev.c) on OpenGL ES 2
//   s30_input.c  the S30's on-screen keyboard for the menus' text fields
#pragma once
#include <GLES2/gl2.h>

int    s30_KmsInit(void);        // on the thread that draws; 0: no screen
void   s30_KmsShutdown(void);
void   s30_ScreenSize(int* w, int* h);   // landscape
GLuint s30_LinkProgram(const char* vs, const char* fs);   // attributes 0 a_position, 1 a_color0, 2 a_color1, 3 a_texcoord0
void   s30_Present(GLuint tex, int x, int y, int w, int h);
