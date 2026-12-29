// RE_EDITOR: the Hangar screen's picture by the game's renderer, as the hangar has it (frontend/select_craft.c), in place of the level:
// with everything the video settings turn on. The models are loaded beside the level's. hangar_ui.cpp says what stands where, once a
// frame while the screen is shown; where this cannot draw (no level is loaded, the materials are used up) it makes a picture on the CPU
// instead (hangar_scene.h). Game thread.
#ifndef EDITOR_HANGAR_GPU_H
#define EDITOR_HANGAR_GPU_H

#include <stdint.h>
#include "editor/hangar_info.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    EDGPU_NEAR,         // among the others
    EDGPU_FIRST,        // floor, ceiling and stars: under them. Given in the order in which the game has its entries
    EDGPU_FAR           // what is outside: the planet, the transports
};

typedef struct EdGpuThing {
    const char *package, *model;    // package: as edgpu_Load had it; NULL: a shadow on the floor
    float turn[9], pos[3];          // turn in rows, with the scale
    int layer;
    int ship;                       // casts shadows, the rest takes them
    const EdPose* pose;             // of its script, NULL none
    float flames;                   // more than 0: one of the game's ships whose engines burn, at this speed
    int shape;                      // the shadow's picture
    float alpha;                    // 0..255, less than 0: as they are
} EdGpuThing;

int  edgpu_Can(void);
int  edgpu_Has(const char* package);
// The package from its files; metal: it takes reflections. 0: it cannot be had, and is not asked for again.
int  edgpu_Load(const char* package, const void* hmt, uint32_t hmtSize, const void* hob, uint32_t hobSize, int metal);
void edgpu_Begin(const float eye[3], const float right[3], const float down[3], const float forward[3], float fov, float farthest);
int  edgpu_Add(const EdGpuThing* t);            // 0: there is no such model
void edgpu_End(void);                           // the next frame shows it
void edgpu_Reset(void);                         // everything is freed: the level goes, or the mods have changed

int  edgpu_Shown(void);                         // GameLoop_Run: this frame is the hangar
void edgpu_Render(void);

#ifdef __cplusplus
}
#endif
#endif
