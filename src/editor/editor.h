// RE_EDITOR: the level editor. Started with -editor [level] (or without, RE_EDITOR_START); the game then goes straight into a level, which stands
// still while it is edited (edit mode), and runs as a mission from the edited data with Play (play mode), until Stop or
// the mission's end brings it back.
//
// editor.c is the C half: the state, the level's files, the hooks in the game. editor_ui.cpp draws the windows with
// Dear ImGui and calls the functions below. Everything runs on the game thread, except where noted.
#ifndef EDITOR_EDITOR_H
#define EDITOR_EDITOR_H

#include <stdint.h>
#include "editor/level_dat.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { ED_LEVELS = 20 };
enum EdMode { ED_EDIT, ED_PLAY };

// ---- the game's hooks ----
int  editor_Enabled(void);                  // -editor was given (any thread)
void editor_ParseCommandLine(const char* cmd);
void editor_SetupPilot(void);              // GameLoop.c, once: the pilot's controls
int  editor_NextLevel(void);                // GameLoop.c: the level to load next, -1: leave the game
int  editor_Craft(void);
void editor_BeforeLoad(void);               // the mod folders for this load
void editor_LevelLoaded(void);              // after GameLoop_Init
void editor_LevelUnloading(void);           // before GameLoop_Shutdown
int  editor_Editing(void);                  // in edit mode with a level loaded (any thread)
int  editor_FarView(void);                  // editing with Far view on: the terrain as far as it can go, the fog with it (any thread)
void editor_AfterCamera(void);              // GameLoop_Run, after Camera_Frame: the editor's view
void editor_Draw(void* drawMsg);            // GameLoop_Run, the draw phase: the actors' models
void editor_Frame(float dt);                // GameLoop_Run, end of the frame: the user interface
int  editor_BlocksGameInput(void);          // gsys_input_di.c (any thread)
void editor_CoverPicture(int rw, int rh, int picW, int picH, int* x, int* y, int* w, int* h);
int  editor_SceneRect(int* x, int* y, int* w, int* h);   // render thread: where the game's picture goes (0: whole window)
int  editor_WndProc(void* hwnd, unsigned msg, unsigned wParam, long lParam);   // window thread: 1 = eaten

// ---- for editor_ui.cpp ----
extern volatile int ed_farView;            // the Far view toggle
typedef struct EdCamera {
    float pos[3];
    float yaw, pitch;                       // degrees; yaw 0 looks along +z, pitch > 0 up
    float fovDeg;                           // vertical
    float speed;                            // units per second
} EdCamera;

typedef struct EdState {
    int mode;                               // EdMode
    int level;                              // loaded level, -1 none
    int docLevel;                           // level of doc, -1 none
    LevelDat doc;                           // the level's actors as edited
    int dirty;
    char mod[64];                           // mods\<mod> receives saved files
    EdCamera cam;
    int selKind, selIndex;                  // selected record, selIndex -1 none
    char status[256];                       // last message for the status bar
} EdState;

EdState* ed_State(void);
const char* ed_LevelName(int level);        // "Mos Eisley" ...
void ed_RequestLevel(int level);            // load another level (edit mode)
void ed_RequestPlay(void);
void ed_RequestStop(void);
void ed_RequestQuit(void);
int  ed_Save(void);                         // the doc into the mod's folder; 1 ok
int  ed_ExportArchive(void);                // a whole DATA.HDR / DATA.DAT with the mod's files, into the mod's folder
const char* ed_ArchiveDir(void);            // the folder of DATA.HDR / DATA.DAT
// The models the level has loaded (the game finds an actor's model only among them); fn once for each.
void ed_ForEachLoadedModel(void (*fn)(const char* name, void* ctx), void* ctx);
void ed_SetStatus(const char* fmt, ...);
void ed_SetProblem(const char* fmt, ...);      // the same for what did not work

// actors
void ed_ActorChanged(int kind, int index);  // its model or place changed: redo what is drawn
void ed_ActorsChanged(void);                // records added or removed
const char* ed_TypeName(int kind, uint16_t type);
const char* ed_KindName(int kind);
int  ed_ActorModel(int kind, int index, char* out, int size);   // model name drawn for it, 0 none
int  ed_ActorRadius(int kind, int index, float* radius);         // its model's bounding sphere, 0 none
int  ed_ActorBounds(int kind, int index, float m[12], float lo[3], float hi[3]);   // its model's box, 0 none

// views: the game's picture inside the window, and rays through it
void ed_SetSceneRect(int x, int y, int w, int h);                // in window pixels; w == 0: whole window
void ed_PictureRect(float* x, float* y, float* w, float* h);     // where the picture is shown (letterboxed)
void ed_ViewMatrices(float view[16], float proj[16]);            // column-major, for ImGuizmo
void ed_CameraBasis(float right[3], float up[3], float fwd[3]);
int  ed_ScreenRay(float sx, float sy, float origin[3], float dir[3]);   // 0 outside the picture
int  ed_RayTerrain(const float origin[3], const float dir[3], float maxDist, float hit[3]);
float ed_GroundHeight(float x, float z);

#ifdef __cplusplus
}
#endif
#endif
