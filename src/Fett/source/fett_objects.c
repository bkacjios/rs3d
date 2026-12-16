// Fett/source/Object.c: class table enumeration, object creation and editor hit testing.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "fett_classio.h"

RE_FUNC(0x00550A90, void, __cdecl, LecList_Init, (void *list));
RE_FUNC(0x00550ABD, void, __cdecl, LecList_Insert, (void *node, void *where, s32 before));

#define g_fettClassCount RE_GLOBAL(0x00659988, s32)
#define g_fettObjectCount RE_GLOBAL(0x00659984, s32)
#define CLASS_ENTRY(i) (&RE_ARRAY(0x006596F0, s32)[(i) * 3])   // vtbl, name, menu text

typedef struct ShareHost {   // g_LecShare (0x708614), the slots used here
    void *slot0_1[2];
    void *(*Acquire)(const char *type, void *entry);   // +0x08
    void *slot3_5[3];
    void *(*Enumerate)(const char *type, s32 index);   // +0x18
    s32 (*Count)(const char *type);                    // +0x1c
} ShareHost;

// 004ec7e6: acquires every published SCROBJECT class into the class table at 0x6596f0
// (vtbl, name, menu text; hotkey char at 0x6597e8, name copy at 0x659930).
s32 __cdecl FettObject_EnumerateClasses(void)
{
    ShareHost *host = RE_GLOBAL(0x00708614, ShareHost *);
    g_fettObjectCount = 0;
    LecList_Init((void *)0x007085F0);
    g_fettClassCount = 0;
    s32 count = host->Count("SCROBJECT");
    for (s32 i = 0; i < count; i++) {
        void *entry = host->Enumerate("SCROBJECT", i);
        if (entry == 0) {
            Insane_ErrorPrintf("%s line %d: GetEntry Error.", "D:\\Scoundrel\\Code\\Fett\\source\\Object.c", 0xc7);
            return -1;
        }
        s32 *c = CLASS_ENTRY(g_fettClassCount);
        c[0] = (s32)host->Acquire("SCROBJECT", entry);
        if (c[0] == 0) {
            Insane_ErrorPrintf("%s line %d: GetEntry Error.", "D:\\Scoundrel\\Code\\Fett\\source\\Object.c", 0xcf);
            return -2;
        }
        FettScrObjVtbl *vt = (FettScrObjVtbl *)c[0];
        c[1] = (s32)vt->Describe(0);
        c[2] = (s32)vt->Describe(3);
        RE_ARRAY(0x006597E8, s32)[g_fettClassCount] = *vt->Describe(5);
        RE_ARRAY(0x00659930, s32)[g_fettClassCount] = c[1];
        g_fettClassCount++;
    }
    return 0;
}
RE_HOOK(0x004EC7E6, FettObject_EnumerateClasses);

// 004ecac2: creates an object of the class (class Create slot), links it into the object list and
// gives it the default rectangle 0,0,100,100. Returns 0 for a bad class or a failed Create.
FettObject *__cdecl FettObject_Create(const char *name, s32 classIndex)
{
    FettObject *obj;
    if (classIndex < 0 || classIndex >= g_fettClassCount) {
        Insane_ErrorPrintf("%s line %d: Invalid Object Type.", "D:\\Scoundrel\\Code\\Fett\\source\\Object.c", 0x11f);
        return 0;
    }
    FettScrObjVtbl *vt = (FettScrObjVtbl *)*CLASS_ENTRY(classIndex);
    if (vt->Create(&obj) != 0)
        return 0;
    obj->vtbl = vt;
    LecList_Insert(&obj->node, (void *)0x007085F0, 0);
    Crt_Strcpy(obj->name, name);
    obj->classIndex = classIndex;
    obj->rect.x = 0;
    obj->rect.y = 0;
    obj->rect.w = 100;
    obj->rect.h = 100;
    obj->anchors[0][0] = 0;
    obj->anchors[0][1] = 0;
    obj->anchors[1][0] = 100;
    obj->anchors[1][1] = 0;
    obj->anchors[2][0] = 100;
    obj->anchors[2][1] = 100;
    obj->anchors[3][0] = 0;
    obj->anchors[3][1] = 100;
    obj->unk_06c = -1;
    obj->color = 0xffffffff;
    obj->unk_074 = 0;
    g_fettObjectCount++;
    return obj;
}
RE_HOOK(0x004ECAC2, FettObject_Create);

// 004f0251: point inside the object rectangle, or inside its quad (anchors) when usePolygon.
// Hidden objects (flag 1) only hit with allowHidden. margin widens the area by one pixel.
// The polygon test divides by anchor extents: an edge with zero extent faults, as in the original.
s32 __cdecl FettObject_HitTest(FettObject *obj, s32 x, s32 y, s32 allowHidden, s32 usePolygon, s32 margin)
{
    if ((obj->flags & 1) && !allowHidden)
        return 0;
    s32 m = margin != 0;
    if (!usePolygon) {
        if (x < obj->rect.x - m || x > obj->rect.x + obj->rect.w + m || y < obj->rect.y - m ||
            y > obj->rect.y + obj->rect.h + m)
            return 0;
        return 1;
    }
    s32(*a)[2] = obj->anchors;
    if (y < (a[1][1] - a[0][1]) * (x - a[0][0]) / (a[1][0] - a[0][0]) + a[0][1] - m)
        return 0;
    if (y > (a[2][1] - a[3][1]) * (x - a[3][0]) / (a[2][0] - a[3][0]) + a[3][1] + m)
        return 0;
    if (x < (a[3][0] - a[0][0]) * (y - a[0][1]) / (a[3][1] - a[0][1]) + a[0][0] - m)
        return 0;
    if (x > (a[2][0] - a[1][0]) * (y - a[1][1]) / (a[2][1] - a[1][1]) + a[1][0] + m)
        return 0;
    return 1;
}
RE_HOOK(0x004F0251, FettObject_HitTest);

// 004f00a7: editor: which handle is under (x, y). 1..4 the corners of the rectangle, 5..8 the
// corners of the anchor quad (objects with flag 2), 9 inside, 10 inside the quad hit area.
s32 __cdecl FettObject_HitHandle(FettObject *obj, s32 x, s32 y)
{
    for (s32 pass = 0; pass < ((obj->flags & 2) != 0) + 1; pass++) {
        s32 pts[8];
        if (pass == 0) {
            pts[0] = obj->rect.x;
            pts[1] = obj->rect.y;
            pts[2] = obj->rect.x + obj->rect.w;
            pts[3] = obj->rect.y;
            pts[4] = obj->rect.x + obj->rect.w;
            pts[5] = obj->rect.y + obj->rect.h;
            pts[6] = obj->rect.x;
            pts[7] = obj->rect.y + obj->rect.h;
        } else {
            for (s32 k = 0; k < 4; k++) {
                pts[k * 2] = obj->anchors[k][0];
                pts[k * 2 + 1] = obj->anchors[k][1];
            }
        }
        for (s32 k = 0; k < 4; k++) {
            s32 dx = x - pts[k * 2];
            if (dx < 0)
                dx = -dx;
            if (dx < 7) {
                s32 dy = y - pts[k * 2 + 1];
                if (dy < 0)
                    dy = -dy;
                if (dy < 7)
                    return k + 1 + pass * 4;
            }
        }
    }
    if ((obj->flags & 2) == 0 || FettObject_HitTest(obj, x, y, 1, 1, 0) == 0)
        return 9;
    return 10;
}
RE_HOOK(0x004F00A7, FettObject_HitHandle);
