// The viewport record (0x705000, one in this build): the camera it shows, the HalView that is rendered and the lists the
// objects add themselves to while a frame is built.
#pragma once
#include "hal/hal.h"
#include "main/object.h"
#include "re/hook.h"

struct Camera;   // main/camera.h

#define MAX_VIEWPORTS 1            // this build has no split screen

// What Camera_RenderViews draws, in this order; the scene itself is view.hal.root.
typedef enum ViewportList {
    VPLIST_FIRST, VPLIST_SECOND,       // behind the scene
    VPLIST_COCKPIT,                    // over it, with the cockpit's own near and far planes
    VPLIST_SCREEN,                     // last, with an identity view matrix
    VPLIST_COUNT
} ViewportList;

// A HalView; its matrix has a name of its own here.
typedef union ViewportView {
    HalView hal;
    struct {
        u8        head[offsetof(HalView, matrix)];
        HalMatrix matrix;              // +0x2c world to view
    };
} ViewportView;
RE_LAYOUT32(ViewportView, 0x5c);

typedef struct Viewport {
    u8                 active;                    // +0x000
    u8                 pad_001[3];
    struct Camera     *camera;                    // +0x004
    ViewportView       view;                      // +0x008 fovDeg: 65 normal, 46.04 in a cutscene
    HalNode           *drawList[VPLIST_COUNT];    // +0x064 cleared each frame
    ClearRectList      clear;                     // +0x074 what Sky_AddClearRects wants cleared; rects = clearRects
    ClearRect          clearRects[4];             // +0x07c
    HalNode            overlayNode;               // +0x09c put at the head of the scene each frame, moved to the camera
    HalObject          overlayObj;                // +0x0e8 its object: the sprites of the effects
} Viewport;
RE_LAYOUT32(Viewport, 0x12c);

RE_VAR(0x00705000, Viewport[1], g_Viewports);

// MSG_DRAW data, built for each viewport by GameLoop_Run.
typedef struct DrawMsgArgs {
    HalView       *view;               // +0x00 its root is the list of the scene's nodes
    HalNode      **drawList[VPLIST_COUNT];  // +0x04 the viewport's
    ClearRectList *clear;              // +0x14 the viewport's
    ObjFrame       camera;             // +0x18 Frame_FromMatrix of the camera's view
    u8             unk_3c[0xc];        // never written
    HalObject     *overlay;            // +0x48 Viewport.overlayObj
    u32            zero;               // +0x4c
} DrawMsgArgs;
RE_LAYOUT32(DrawMsgArgs, 0x50);
