// rogue_camfix.dll only: the math helpers camera.cpp calls, forwarded to the game's own
// functions (in rogue_re.dll they come from src/main/rsmath.cpp, which also hooks them).
#include "re/hook.h"
#include "simulation/sim.h"

typedef void(__cdecl* NormFn)(HalVec3*);
typedef void(__cdecl* AddScaledFn)(HalVec3*, HalVec3*, f32, HalVec3*);
typedef void(__cdecl* FromPosEulerFn)(HalMatrix*, HalVec3*, f32*);

void __cdecl Vec_SafeNormalize(HalVec3* v) { ((NormFn)0x00477A20)(v); }
void __cdecl Vec_AddScaled(HalVec3* out, HalVec3* a, f32 s, HalVec3* b) { ((AddScaledFn)0x00477A9B)(out, a, s, b); }
void __cdecl Mtx_FromPosEuler(HalMatrix* m, HalVec3* pos, f32* euler) { ((FromPosEulerFn)0x00477ED2)(m, pos, euler); }

// Camera helpers that rogue_re.dll decompiles in src/main/camera_util.c.
#include "simulation/camera.h"
typedef void(__cdecl* VoidFn)(void);
typedef void(__cdecl* LookAtFn)(HalMatrix*, HalMatrix*, f32*, f32);
typedef void(__cdecl* CamFn)(Camera*);
void __cdecl Camera_SaveListenerPos(void) { ((VoidFn)0x0045D89B)(); }
void __cdecl Camera_LookAt(HalMatrix* eye, HalMatrix* target, f32* hpr, f32 roll) { ((LookAtFn)0x0045DBC6)(eye, target, hpr, roll); }
void __cdecl Camera_ReleaseTarget(Camera* cam) { ((CamFn)0x0045F0D1)(cam); }
