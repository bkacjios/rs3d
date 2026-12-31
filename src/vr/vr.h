// VR through OpenXR, for headsets on 64-bit Windows and Linux (-vr, RE_VR=1 or "VR" in rogue_re.ini), and for the Android app
// on a headset itself (Steam Frame), where it is on by itself. Not original code.
//
// In a mission each frame of the game is drawn once for each eye (modern_RenderFrame), with the head's movement added to the
// game's camera (vr_ApplyHead). The HUD stands as a picture ahead of the ship. Mission select, the hangar and the cutscenes
// are around the player in the same way (vr_Scene). Everything else, the menus, is a picture on a screen in front of them.
#pragma once
#include "re/hook.h"
#include "hal/hal.h"
#if defined(RE_64) && defined(RE_SDL) && defined(RE_ENHANCEMENTS) && defined(RE_MODERN_RENDERER) && !defined(__APPLE__)
#define RE_VR

// From a view of the game to one eye: x, y and distance on the picture, -1..1 when divided by the distance; y is down.
typedef struct ModernEye {
    f32 world[3][4];       // from the head's view, which the scene is drawn with
    f32 cockpit[3][4];     // the same for the cockpit, whose model is larger than the world's
    f32 hud[3][4];         // from a direction in the view of the ship's camera (x, y, 1), and 1 / its distance in metres: the HUD
} ModernEye;

void vr_FromCommandLine(const char* line);

// ---- the game's thread ----
int  vr_Running(void);                            // the headset shows what is drawn
int  vr_EyeSize(s32* w, s32* h);                  // 0: no VR
void vr_ApplyHead(int on);                        // the camera of the viewport with the head's movement and the eyes' field of view, or as it was
enum { VR_VIEW_WORLD, VR_VIEW_COCKPIT, VR_VIEW_HUD, VR_VIEW_ROOM };
void vr_SetView(int kind);                        // Camera_RenderViews: what hal_RenderView is about to draw
void vr_NoteView(void);                           // hal_RenderView: one more view in the frame's list
int  vr_ViewKind(u32 ordinal);
void vr_NoteReticle(void);                        // the view's 2D pictures so far are aimed at something far away
int  vr_IsReticle(const HalBitmap* bitmap);       // hal_EmitBitmap, in the order of the list
f32  vr_HudDistance(void);                        // metres
void vr_InShip(const f32 view[3], f32 out[3]);    // from the head's view in the cockpit to the ship's camera, in metres
void vr_ShipCamera(int on);                       // (1) ... (0): in between, the camera as it was, for what the ship's own view shows
void vr_FrameTime(f32* dt);                        // the time that the game moves by in this frame
enum { VR_SCENE_FILM, VR_SCENE_COCKPIT, VR_SCENE_BRIDGE, VR_SCENE_HANGAR };
void vr_Scene(HalView* view, int kind);           // a scene outside the missions: its view with the head's movement, until ...
int vr_FilmFog(void);                              // the opening, whose fog goes by the depth from the film's camera, not by the distance
const f32* vr_InScene(const f32 view[3]);          // a point of the view as the scene's own camera sees it
void vr_Veil(f32 open, f32 ground);                // before vr_Scene: how much past the film's frame modern_Veil's models are seen, 0: not at
                                                   // all; how much the ground is hidden, 0..1
f32 vr_GroundVeil(void);
f32 vr_Veiled(const f32 inScene[3]);               // 0..1: how much such a model is hidden at that point
void vr_Grow(f32 part);                           // before vr_Scene, 0..1: from a picture on the screen to a scene all around
void vr_SceneEnd(HalView* view);                  // before hal_EndFrame
s32  vr_ViewHeight(const HalView* view);          // as the game set it: for the eyes it has no black bars
f32  vr_RoomScale(void);                          // VR_VIEW_ROOM: the room's units for one of a mission's
f32  vr_RectScale(void);                          // of the 2D pictures that lie in a view of the world
int  vr_World(void);                              // hal_EndFrame: the frame just made is to be drawn for each eye; asked once
int  vr_Pointer(f32* x, f32* y);                  // the menus' cursor, asked each frame: 0..1 on the picture; returns 0: none, 1, 3: pressed
void vr_PadWait(int on);                          // the joystick page waits for a button or axis: the triggers count as such
int  vr_Seeing(void);                             // between vr_ApplyHead(1) and (0)
const ModernEye* vr_Eye(int eye);

// ---- modern_dev.c's thread ----
int  vr_Session(void);                            // there is a headset, perhaps not worn
int  vr_Alone(void);                              // after vr_Prepare: nothing is shown in a window, there may be none (Android)
int  vr_Prepare(void);                            // before the Vulkan device is made; 0: no headset
int  vr_Begin(void);                              // it is there
void vr_End(void);
enum { VR_LEFT, VR_RIGHT, VR_SCREEN, VR_PICTURES };
u16  vr_Target(int picture, u16* w, u16* h);      // bgfx's frame buffer
int  vr_Limit(void);                              // 0..MODERN_LIMITS: how much less is drawn, as the headset cannot keep up
void vr_NoteGpu(f32 ms);                          // how long the graphics card drew an eye's picture
int  vr_Pointing(void);                           // the laser pointer moves over the screen: vr_Again, whenever there is nothing else to do
void vr_Again(void);                              // the same picture on the screen for one more frame
void vr_Submit(int world, f32 aspect);            // what was drawn into them (bgfx_frame) to the headset; waits for the next frame
#else
#define vr_ApplyHead(on) ((void)0)
#define vr_ShipCamera(on) ((void)0)
#define vr_SetView(kind) ((void)0)
#define vr_NoteView() ((void)0)
#ifdef RE_3DS                                     // its 3D screen puts them far away as well (n3ds_dev.c)
void vr_NoteReticle(void);
int  vr_IsReticle(const HalBitmap* bitmap);
#else
#define vr_NoteReticle() ((void)0)
#endif
#define vr_Scene(view, kind) ((void)0)
#define vr_SceneEnd(view) ((void)0)
#define vr_ViewHeight(view) ((view)->height)
#endif
