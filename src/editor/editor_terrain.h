// RE_EDITOR: the level's terrain as the editor changes it (editor_terrain.c). Not original code.
#ifndef RE_EDITOR_TERRAIN_H
#define RE_EDITOR_TERRAIN_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum TerMode { TER_RAISE, TER_SMOOTH, TER_FLATTEN };

typedef struct TerBrush {
    int mode;               // TerMode
    int lower;              // TER_RAISE: lower instead
    float x, z;             // centre, world
    float radius;           // world units
    float strength;         // TER_RAISE: units a second at the centre; the others: how fast they get there
    float target;           // TER_FLATTEN: world y to flatten to
} TerBrush;

int  ter_Load(int level);                   // after the level is loaded: the map as the editor's; 0 failed
void ter_Free(void);                        // before the level goes
int  ter_Loaded(void);
int  ter_Changed(void);                     // edited since loaded or saved
int  ter_AnyEdited(void);                   // any cell other than the file's
int  ter_Width(void);                       // cells
int  ter_Height(void);
int  ter_RecordsUsed(void);
int  ter_RecordsMax(void);
int  ter_NumCodes(void);

int  ter_Brush(const TerBrush* b, float dt);           // 0: the map is out of records
int  ter_Paint(float x, float z, float radius, int code);
int  ter_CellAt(float x, float z, int* cx, int* cz);
int  ter_Code(int cx, int cz);
int  ter_ApplyCells(int x0, int z0, int x1, int z1);
unsigned ter_Version(void);                 // changes with every change of the terrain

size_t ter_StateSize(void);                 // undo: the samples and codes
void ter_SaveState(void* out);
void ter_LoadState(const void* in);

uint8_t* ter_Write(uint32_t* size);         // the map file, malloc'ed
void ter_Saved(void);

#ifdef __cplusplus
}
#endif
#endif
