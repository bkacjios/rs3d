// RE_EDITOR: Dear ImGui for the level editor, over bgfx (edui_bgfx.cpp).
// Three threads touch it, like the rest of the modern renderer:
//  - the window thread hands it the window's messages (edui_WndProc),
//  - the game thread builds the user interface (edui_BeginFrame .. edui_EndFrame) and keeps the result,
//  - the render thread draws the last kept result (edui_Render) whenever modern_dev.c's Frame shows a picture.
#ifndef EDITOR_EDUI_H
#define EDITOR_EDUI_H

#ifdef __cplusplus
extern "C" {
#endif

// Window thread. Returns 1 when the user interface wants the message for itself (the game then does not see it).
int edui_WndProc(void* hwnd, unsigned msg, unsigned wParam, long lParam);

// Game thread.
void edui_Init(void* hwnd);                   // the game's window
int  edui_BeginFrame(float dt);          // 0: not initialised; otherwise ImGui::NewFrame has run
void edui_EndFrame(void);
int  edui_WantsMouse(void);              // the last frame's ImGui io.WantCaptureMouse
int  edui_WantsKeyboard(void);

// Render thread, inside modern_dev.c's Frame, after the picture of the game.
void edui_Render(unsigned short view, unsigned width, unsigned height);
void edui_DeviceLost(void);              // bgfx is shut down: the textures and programs are gone

// A texture the render thread already has (bgfx handle index) shown with ImGui::Image: id for ImTextureID.
#define EDUI_TEX_EXTERNAL 0x10000u

#ifdef __cplusplus
}
#endif
#endif
