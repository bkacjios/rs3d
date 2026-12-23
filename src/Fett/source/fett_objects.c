// Fett/source/Object.c: class table enumeration, object creation and editor hit testing.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "fett_classio.h"

RE_FUNC(0x00550A90, void, __cdecl, LecList_Init, (void *list));
RE_FUNC(0x00550ABD, void, __cdecl, LecList_Insert, (void *node, void *where, s32 before));

#define g_fettClassCount RE_GLOBAL(0x00659988, s32)
#define g_fettObjectCount RE_GLOBAL(0x00659984, s32)

typedef struct ShareHost {   // g_LecShare (0x708614), the slots used here
    void *slot0_1[2];
    void *(* Acquire)(const char *type, void *entry);   // +0x08
    void *slot3_5[3];
    void *(* Enumerate)(const char *type, s32 index);   // +0x18
    s32 (* Count)(const char *type);                    // +0x1c
} ShareHost;
RE_VAR(0x00708614, ShareHost *, g_LecShare);
RE_VAR(0x00659930, const char *[20], g_fettClassNames);   // names of the classes, for the "Choose an object type" dialog
RE_VAR_DEF(0x00659930, 0x50, const char *[20], g_fettClassNames);

// 004ec7e6: acquires every published SCROBJECT class into the class table at 0x6596f0
// (vtbl, name, menu text; hotkey char at 0x6597e8, name copy in g_fettClassNames).
s32 __cdecl FettObject_EnumerateClasses(void)
{
    ShareHost *host = g_LecShare;
    g_fettObjectCount = 0;
    LecList_Init((void *)&g_fettObjList);
    g_fettClassCount = 0;
    s32 count = host->Count("SCROBJECT");
    for (s32 i = 0; i < count; i++) {
        void *entry = host->Enumerate("SCROBJECT", i);
        if (entry == 0) {
            Insane_ErrorPrintf("%s line %d: GetEntry Error.", "D:\\Scoundrel\\Code\\Fett\\source\\Object.c", 0xc7);
            return -1;
        }
        FettClass *c = &g_fettClasses[g_fettClassCount];
        c->vtbl = (FettScrObjVtbl *)host->Acquire("SCROBJECT", entry);
        if (c->vtbl == NULL) {
            Insane_ErrorPrintf("%s line %d: GetEntry Error.", "D:\\Scoundrel\\Code\\Fett\\source\\Object.c", 0xcf);
            return -2;
        }
        FettScrObjVtbl *vt = c->vtbl;
        c->name = (const char *)vt->Describe(0);
        c->menuText = (const char *)vt->Describe(3);
        RE_ARRAY(0x006597E8, s32)[g_fettClassCount] = *vt->Describe(5);
        g_fettClassNames[g_fettClassCount] = c->name;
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
    FettScrObjVtbl *vt = g_fettClasses[classIndex].vtbl;
    if (vt->Create(&obj) != 0)
        return 0;
    obj->vtbl = vt;
    LecList_Insert(&obj->node, (void *)&g_fettObjList, 0);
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
    obj->borderColor = -1;
    obj->color = 0xffffffff;
    obj->backColor = 0;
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

// ---- obj_ObjectSetVal / obj_ObjectGetVal ----------------------------------------------------------
// Property access of the script natives. Message 0x101.. are the generic properties; anything else goes to the class
// (vtbl SetValue +0x44 / GetValue +0x48) and its result is returned. The generic properties return 0.
RE_VAR(0x00659998, FettObject *, g_objLastSetNull);  // set by the all -1 call of SetVal (a reset marker)
RE_VAR_DEF(0x00659998, 0x4, FettObject *, g_objLastSetNull);
RE_VAR(0x00659990, FettObject *, g_hilite);
#define g_objInputBusy RE_GLOBAL(0x0065999C, s32)
#define OBJ_MSGBUF ((char *)RE_ADDR(0x00659680))                        // text buffer printed in the null pointer message

RE_FUNC(0x0050309C, void, __cdecl, FettDirty_Add, (InsaneRect * r));
void __cdecl FettObject_Select(FettObject *a, FettObject *b, s32 force, s32 invalidate);
RE_FUNC(0x004ECA7C, void, __cdecl, FettObject_SetHilite_v, (FettObject * obj));

// 004ecd46: sets a generic property. 0x101 rect (a,b,c,d = x,y,w,h); 0x102 a = shown, b = flag bit 0;
// 0x103 borderColor; 0x104 colour; 0x105 backColor; 0x106 borderWidth; 0x107 borderGap; 0x108 a = flag 0x2000 clear; 0x109 anchor a
// (0..3) = (b, c); 0x10a a = flag 4 (a > 1 also deselects), b = flag 0x1000. All arguments -1 only records the object
// (0x659998). A null object prints the error and returns 0.
s32 __cdecl obj_ObjectSetVal(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d)
{
    if (msg == -1 && a == -1 && b == -1 && c == -1 && d == -1) {
        g_objLastSetNull = obj;
        return 0;
    }
    if (obj == 0) {
        Insane_ErrorPrintf(STR(RE_ADDR(0x0060E4C8)), STR(RE_ADDR(0x0060E4A0)), 0x19e, OBJ_MSGBUF, msg, a, b, c, d);
        return 0;
    }
    switch (msg) {
    case 0x101:
        obj->laidOut = 0;
        obj->rect.x = a;
        obj->rect.y = b;
        obj->rect.w = c;
        obj->rect.h = d;
        break;
    case 0x102: {
        u32 old = obj->flags;
        if (a != 0)
            obj->flags &= ~0x100u;
        else
            obj->flags |= 0x100;
        if (b != 0)
            obj->flags |= 1;
        else
            obj->flags &= ~1u;
        if (old != obj->flags)
            obj->laidOut = 0;
#ifdef RE_FIXES
        // Hidden, it is not drawn, and nothing marked what is under it to be drawn again: a dialog closed (the quit
        // question's "No") stayed on the screen, going a piece at a time where the mouse over the buttons redrew them.
        // With its border, which is drawn around the rectangle (borderWidth and borderGap wide, as in FettText_Draw): the video
        // page's boxes left their empty frames when a renderer without them was picked.
        if (!(old & 0x100) && (obj->flags & 0x100)) {
            const s32 grow = obj->borderWidth + obj->borderGap;
            InsaneRect r = {obj->rect.x - grow, obj->rect.y - grow, obj->rect.w + grow * 2, obj->rect.h + grow * 2};
            FettDirty_Add(&r);
        }
#endif
        g_objInputBusy = 0;
        break;
    }
    case 0x103:
        obj->borderColor = a;
        obj->laidOut = 0;
        break;
    case 0x104:
        obj->color = a;
        obj->laidOut = 0;
        break;
    case 0x105:
        obj->backColor = a;
        obj->laidOut = 0;
        break;
    case 0x106:
        obj->borderWidth = a;
        obj->laidOut = 0;
        break;
    case 0x107:
        obj->borderGap = a;
        obj->laidOut = 0;
        break;
    case 0x108:
        if (a != 0)
            obj->flags |= 0x2000;
        else
            obj->flags &= ~0x2000u;
        obj->laidOut = 0;
        break;
    case 0x109:
        if (a >= 0 && a < 4) {
            obj->anchors[a][0] = b;
            obj->anchors[a][1] = c;
        }
        break;
    case 0x10a: {
        u32 old = obj->flags;
        if (a > 1)
            FettObject_Select(obj, 0, 0, 0);
        if (a != 0)
            obj->flags |= 4;
        else
            obj->flags &= ~4u;
        if (b != 0)
            obj->flags |= 0x1000;
        else
            obj->flags &= ~0x1000u;
        if (old != obj->flags) {
            obj->laidOut = 0;
            if (a != 0)
                FettObject_SetHilite_v(obj);
        }
        break;
    }
    default:
        break;
    }
    return obj->vtbl->SetValue(obj, msg, a, b, c, d);
}
RE_HOOK(0x004ECD46, obj_ObjectSetVal);

// 004ed0a1: reads a generic property into the addresses a, b, c (script values; each may be null); the counterpart of the above.
// 0x101 rect; 0x102 *a = shown, *b = flag 1; 0x103 borderColor; 0x104 colour; 0x105 backColor; 0x106 borderWidth; 0x107 borderGap;
// 0x108 *a = flag 0x2000 clear; 0x109 anchor a (index, not a pointer) into *b, *c; 0x10a *a = flags & 4, *b = flags &
// 0x1000; 0x10b copies the name to a. Other messages go to the class, whose result is returned; the generic ones return 0.
s32 __cdecl obj_ObjectGetVal(FettObject *obj, s32 msg, s32 va, s32 vb, s32 vc, s32 vd)
{
    u32 *a = Clami_PointerOfValue(va), *b = Clami_PointerOfValue(vb), *c = Clami_PointerOfValue(vc), *d = Clami_PointerOfValue(vd);
    if (obj == 0) {
        Insane_ErrorPrintf(STR(RE_ADDR(0x0060E538)), STR(RE_ADDR(0x0060E510)), 0x208, OBJ_MSGBUF, msg, va, vb, vc, vd);
        return 0;
    }
    switch (msg) {
    case 0x101:
        if (a != 0)
            *a = obj->rect.x;
        if (b != 0)
            *b = obj->rect.y;
        if (c != 0)
            *c = obj->rect.w;
        if (d != 0)
            *d = obj->rect.h;
        break;
    case 0x102:
        if (a != 0)
            *a = (obj->flags & 0x100) == 0;
        if (b != 0)
            *b = (obj->flags & 1) != 0;
        break;
    case 0x103:
        if (a != 0)
            *a = obj->borderColor;
        break;
    case 0x104:
        if (a != 0)
            *a = obj->color;
        break;
    case 0x105:
        if (a != 0)
            *a = obj->backColor;
        break;
    case 0x106:
        if (a != 0)
            *a = obj->borderWidth;
        break;
    case 0x107:
        if (a != 0)
            *a = obj->borderGap;
        break;
    case 0x108:
        if (a != 0)
            *a = (obj->flags & 0x2000) == 0;
        break;
    case 0x109:
        if (va >= 0 && va < 4) {
            if (b != 0)
                *b = obj->anchors[va][0];
            if (c != 0)
                *c = obj->anchors[va][1];
        }
        break;
    case 0x10a:
        if (a != 0)
            *a = obj->flags & 4;
        if (b != 0)
            *b = obj->flags & 0x1000;
        break;
    case 0x10b:
        if (a != 0)
            Crt_Strcpy((char *)a, obj->name);
        break;
    default:
        return obj->vtbl->GetValue(obj, msg, va, vb, vc, vd);
    }
    return 0;
}
RE_HOOK(0x004ED0A1, obj_ObjectGetVal);

// ---- FettObject_Relayout ---------------------------------------------------------------------------
RE_FUNC(0x0059E274, double, __cdecl, Fett_crt_sqrt, (double x));
RE_FUNC(0x0050309C, void, __cdecl, FettDirty_Add_r, (InsaneRect * r));

// 004f03c8: lays out one object at time `ticks`: works out the animation position t (16.16, 0 before the start tick
// 0x10000 after the end or for a static object (length 0)) and passes it to the class Layout slot (vtbl +0x24) as
// Layout(obj, t, invalidate, ticks). With ease in / ease out lengths the position is bent: the first and last parts of
// the run follow a parabola and the middle part is linear (the split is the mean of the two ramp sizes). The float
// variables are stored to memory at the points where the original stores them, intermediate results are 80 bit.
// With `force` and `invalidate` the object's rectangle is added to the dirty list afterwards.
void __cdecl FettObject_Relayout(FettObject *obj, s32 ticks, s32 invalidate, s32 force)
{
    s32 t;
    if (obj->animLength != 0 && ticks <= obj->animStart) {
        t = 0;
    } else if (ticks >= obj->animLength + obj->animStart || obj->animLength == 0) {
        t = 0x10000;
    } else {
        t = (s32)((u32)(ticks - obj->animStart) << 16) / obj->animLength;
        if (obj->animEaseOut != 0 || obj->animEaseIn != 0) {
            s32 flip = 0;
            s32 ein = obj->animEaseIn, eout = obj->animEaseOut;
            volatile float f1, f2, f3, f4, f5, absf, r;
            s32 q1 = (s32)((u32)((ein + 10) * (ein + 10)) << 16) / ((eout + ein + 0x14) * 0x78);
            f1 = (float)q1;
            s32 q2 = (s32)((u32)((eout + 10) * (eout + 10)) << 16) / ((eout + ein + 0x14) * 0x78);
            f2 = (float)(0x10000 - q2);
            f3 = (float)(((long double)f1 + (long double)f2) * 0.5);
            if ((long double)t <= (long double)f3) {
                f4 = (float)t;
            } else {
                f1 = (float)(65536.0f - (long double)f2);
                f4 = (float)(65536.0f - (long double)t);
                f3 = (float)(65536.0f - (long double)f3);
                flip = 1;
            }
            long double d = (long double)f3 - (long double)f1 * 2.0;
            f5 = (float)d;
            if (d < 0.0f)
                absf = -(float)f5;
            else
                absf = f5;
            if ((long double)absf < (long double)0.001)
                f5 = 0.001f;
            long double sum = (long double)f4 * (long double)f5 + (long double)f1 * (long double)f1;
            long double root = Fett_crt_sqrt((double)sum);
            r = (float)((root - (long double)f1) / (long double)f5);
            t = (s32)((long double)32768.0f * (long double)r * (long double)r);
            if (flip != 0)
                t = 0x10000 - t;
        }
    }
    obj->vtbl->Layout(obj, t, invalidate, ticks);
    if (force != 0 && invalidate != 0)
        FettDirty_Add_r(&obj->rect);
}
RE_HOOK(0x004F03C8, FettObject_Relayout);

// ---- FettObject_ReadObjList ------------------------------------------------------------------------
#define g_fettReadingObjects RE_GLOBAL(0x00659994, s32)   // 1 while a view's object list is being read
RE_VAR(0x0070865C, void* *, g_fettScript);  // SCRIPT service: slot 5 (+0x14) compiles the object's script

// 004ed304: reads the object list of a view file (text lines, FILE service Gets). The first line gives the object
// count (second token); each object is eleven lines: its name (second token), "<class name> <class index>", the
// rectangle, the eight anchor numbers, "%d %ld %d %d %d" into cursor / flags / mode / sound / unrolloverSound, "%d %d %lx", "%lx %lx",
// the four animation numbers, then three record references (class data start, link view, link target). Then the
// script compiled from `parseCtx` is stored in `code`, the class ReadScript slot reads the rest, and `isSubView` marks the
// object with flag 0x10000. The class is found by the menu text: first the entry `class index` of the table, else the
// first entry with that text (which also replaces the index). Quirks kept: the class found stays set across objects
// (an unknown class after a known one reuses it), the index of the first test is not range checked, and the
// "Unknown screen object" return leaves the reading flag set. Returns the last object (0 when the count is 0 or the
// last allocation failed; the original returns an uninitialised stack word if the loop never ran).
FettObject *__cdecl FettObject_ReadObjList(void *file, void *parseCtx, s32 isSubView)
{
    char line[0x100];
    char refName[0x58];
    char className[0x58];
    s32 count, classIndex = 0;
    FettScrObjVtbl *classVtbl = 0;
    FettObject *obj = 0;
    g_fettReadingObjects = 1;
    g_fettFile->Gets(file, line, 0x4f);
    Crt_Sscanf(FettSkipTokens(line, 1), "%d", &count);
    for (s32 i = 0; i < count; i++) {
        g_fettFile->Gets(file, line, 0x4f);
        FettDb_ReadRecordRef(refName, FettSkipTokens(line, 1));
        g_fettFile->Gets(file, line, 0x4f);
        Crt_Sscanf(line, "%s %d", className, &classIndex);
        if (strcmp(className, g_fettClasses[classIndex].menuText) == 0) {
            classVtbl = g_fettClasses[classIndex].vtbl;
        } else {
            for (s32 k = 0; k < g_fettClassCount; k++) {
                if (strcmp(className, g_fettClasses[k].menuText) == 0) {
                    classIndex = k;
                    classVtbl = g_fettClasses[classIndex].vtbl;
                    break;
                }
            }
        }
        if (classVtbl == 0) {
            Insane_ErrorPrintf("%s line %d: Unknown screen object.", "D:\\Scoundrel\\Code\\Fett\\source\\Object.c", 0x27e);
            return 0;
        }
        obj = FettObject_Create(refName, classIndex);
        if (obj == 0) {
            Insane_ErrorPrintf("%s line %d: Error allocating object block", "D:\\Scoundrel\\Code\\Fett\\source\\Object.c", 0x2bb);
            continue;
        }
        g_fettFile->Gets(file, line, 0x4f);
        Crt_Sscanf(line, "%d %d %d %d", &obj->rect.x, &obj->rect.y, &obj->rect.w, &obj->rect.h);
        g_fettFile->Gets(file, line, 0x4f);
        Crt_Sscanf(line, "%d %d %d %d %d %d %d %d", &obj->anchors[0][0], &obj->anchors[0][1], &obj->anchors[1][0],
                   &obj->anchors[1][1], &obj->anchors[2][0], &obj->anchors[2][1], &obj->anchors[3][0], &obj->anchors[3][1]);
        g_fettFile->Gets(file, line, 0x4f);
        Crt_Sscanf(line, "%d %ld %d %d %d", &obj->cursor, &obj->flags, &obj->mode, &obj->sound, &obj->unrolloverSound);
        g_fettFile->Gets(file, line, 0x4f);
        Crt_Sscanf(line, "%d %d %lx", &obj->borderWidth, &obj->borderGap, &obj->borderColor);
        g_fettFile->Gets(file, line, 0x4f);
        Crt_Sscanf(line, "%lx %lx", &obj->color, &obj->backColor);
        g_fettFile->Gets(file, line, 0x4f);
        Crt_Sscanf(line, "%ld %ld %ld %ld", &obj->animStart, &obj->animLength, &obj->animEaseIn, &obj->animEaseOut);
        g_fettFile->Gets(file, line, 0x4f);
        FettDb_ReadRecordRef(obj->groupName, line);
        g_fettFile->Gets(file, line, 0x4f);
        FettDb_ReadRecordRef(obj->linkView, FettSkipTokens(line, 0));
        g_fettFile->Gets(file, line, 0x4f);
        FettDb_ReadRecordRef(obj->linkTarget, FettSkipTokens(line, 0));
        obj->parseCtx = parseCtx;
        obj->code = (void *)(uintptr_t)(u32)((s32(__cdecl *)(void *, void *))g_fettScript[5])(file, parseCtx);
        obj->vtbl->ReadScript(file, obj);
        if (isSubView != 0)
            obj->flags |= 0x10000;
    }
    g_fettReadingObjects = 0;
    return obj;
}
RE_HOOK(0x004ED304, FettObject_ReadObjList);

// ---- FettObject_WriteObjList ------------------------------------------------------------------------
#define g_fettObjLast g_fettObjList.last   // object list: last node (list head 0x7085f0)

// 004ed828: writes the object list of a view file, the counterpart of FettObject_ReadObjList: "<indent>OBJLIST <n>"
// and, for every object, the eleven lines the reader expects (see there) with each line indented by `indent` tabs
// (+1 / +2), then the object's script (SCRIPT service slot 6) and the class WriteScript slot with indent + 2. Objects
// with flag 0x10080 are left out (sub view objects, and flag 0x80); unless `all` is set only the selected ones (flag 4)
// are written. The list is walked from its last node backwards. Nothing is returned (the callers ignore eax).
// The indent buffer holds 0x58 bytes: an indent above 0x57 overflows it in the original too.
void __cdecl FettObject_WriteObjList(void *file, s32 indent, s32 all)
{
    char tabs[0x58];
    s32 count = 0;
    tabs[0] = 0;
    for (s32 i = 0; i < indent; i++)
        Crt_Strcat(tabs, "\t");
    for (LecNode *n = g_fettObjLast; n != (LecNode *)&g_fettObjList; n = n->pred) {
        FettObject *o = (FettObject *)n;
        if ((all != 0 || (o->flags & 4) != 0) && (o->flags & 0x10080) == 0)
            count++;
    }
    g_fettFile->Printf(file, "%sOBJLIST %d\n", tabs, count);
    for (LecNode *n = g_fettObjLast; n != (LecNode *)&g_fettObjList; n = n->pred) {
        FettObject *o = (FettObject *)n;
        if (all == 0 && (o->flags & 4) == 0)
            continue;
        if ((o->flags & 0x10080) != 0)
            continue;
        g_fettFile->Printf(file, "%s\tOBJECT %s\n", tabs, o->name);
        g_fettFile->Printf(file, "%s\t\t%s  %d\n", tabs, g_fettClasses[o->classIndex].menuText, o->classIndex);
        g_fettFile->Printf(file, "%s\t\t%d %d %d %d\n", tabs, o->rect.x, o->rect.y, o->rect.w, o->rect.h);
        g_fettFile->Printf(file, "%s\t\t%d %d %d %d %d %d %d %d\n", tabs, o->anchors[0][0], o->anchors[0][1], o->anchors[1][0],
                           o->anchors[1][1], o->anchors[2][0], o->anchors[2][1], o->anchors[3][0], o->anchors[3][1]);
        g_fettFile->Printf(file, "%s\t\t%d %ld %d %d %d\n", tabs, o->cursor, o->flags, o->mode, o->sound, o->unrolloverSound);
        g_fettFile->Printf(file, "%s\t\t%d %d %lx\n", tabs, o->borderWidth, o->borderGap, o->borderColor);
        g_fettFile->Printf(file, "%s\t\t%lx %lx\n", tabs, o->color, o->backColor);
        g_fettFile->Printf(file, "%s\t\t%ld %ld %ld %ld\n", tabs, o->animStart, o->animLength, o->animEaseIn, o->animEaseOut);
        g_fettFile->Printf(file, "%s\t\t%s\n", tabs, o->groupName);
        g_fettFile->Printf(file, "%s\t\t%s\n", tabs, o->linkView);
        g_fettFile->Printf(file, "%s\t\t%s\n", tabs, o->linkTarget);
        ((void(__cdecl *)(void *, void *, s32))g_fettScript[6])(file, o->code, indent + 2);
        o->vtbl->WriteScript(file, o, indent + 2);
    }
}
RE_HOOK(0x004ED828, FettObject_WriteObjList);

// ---- editor: resize / move drag ------------------------------------------------------------------------
#define g_dragRect RE_ARRAY(0x00659670, s32)    // rectangle (x, y, w, h) of the object when the drag started
#define g_dragAnchors RE_ARRAY(0x00659910, s32) // its 8 anchor numbers (+0x44 .. +0x60)
#define g_dragStartX RE_GLOBAL(0x006596E8, s32) // mouse position at the start
#define g_dragStartY RE_GLOBAL(0x006597E0, s32)

// 004efa38: edit handle drag of the selected object. `handle`: 1 top left, 2 top right, 3 bottom right, 4 bottom left (resize the
// rectangle, kept inside 0 .. viewW / viewH and at least 1 pixel big), 5 .. 8 the four anchor points (clamped against each
// other), 9 moves the rectangle and the anchors, 10 only the anchors. The class may handle the drag itself (ResizeQuery,
// vtbl slot 15, which may change dx / dy; nonzero ends the call). With `apply` != 0 the call only records the start (rectangle,
// anchors and the mouse position dx, dy); otherwise dx, dy are the mouse position and the change from the start is applied.
void __cdecl FettObject_ResizeDrag(FettObject *obj, s32 handle, s32 dx, s32 dy, s32 viewW, s32 viewH, s32 apply)
{
    s32 *R = g_dragRect;
    s32 *A = g_dragAnchors;
    if (obj->vtbl->ResizeQuery(obj, handle, &dx, &dy, viewW, viewH, apply) != 0)
        return;
    if (apply != 0) {
        for (s32 i = 0; i < 4; i++)
            R[i] = (&obj->rect.x)[i];
        for (s32 i = 0; i < 8; i++)
            A[i] = (&obj->anchors[0][0])[i];
        g_dragStartX = dx;
        g_dragStartY = dy;
        return;
    }
    dx -= g_dragStartX;
    dy -= g_dragStartY;
    switch (handle) {
    case 1:
        if (R[0] + dx < 0) dx = -R[0];
        if (R[2] - dx < 1) dx = R[2] - 1;
        if (R[1] + dy < 0) dy = -R[1];
        if (R[3] - dy < 1) dy = R[3] - 1;
        obj->rect.x = R[0] + dx;
        obj->rect.y = R[1] + dy;
        obj->rect.w = R[2] - dx;
        obj->rect.h = R[3] - dy;
        break;
    case 2:
        if (R[0] + R[2] + dx > viewW) dx = viewW - R[0] - R[2];
        if (R[2] + dx < 1) dx = -R[2] + 1;
        if (R[1] + dy < 0) dy = -R[1];
        if (R[3] - dy < 1) dy = R[3] - 1;
        obj->rect.w = R[2] + dx;
        obj->rect.y = R[1] + dy;
        obj->rect.h = R[3] - dy;
        break;
    case 3:
        if (R[0] + R[2] + dx > viewW) dx = viewW - R[0] - R[2];
        if (R[2] + dx < 1) dx = -R[2] + 1;
        if (R[1] + R[3] + dy > viewH) dy = viewH - R[1] - R[3];
        if (R[3] + dy < 1) dy = -R[3] + 1;
        obj->rect.w = R[2] + dx;
        obj->rect.h = R[3] + dy;
        break;
    case 4:
        if (R[0] + dx < 0) dx = -R[0];
        if (R[2] - dx < 1) dx = R[2] - 1;
        if (R[1] + R[3] + dy > viewH) dy = viewH - R[1] - R[3];
        if (R[3] + dy < 1) dy = -R[3] + 1;
        obj->rect.x = R[0] + dx;
        obj->rect.w = R[2] - dx;
        obj->rect.h = R[3] + dy;
        break;
    case 5:
    case 6:
    case 7:
    case 8: {
        // anchor handle h moves the point (A[2(h-5)], A[2(h-5)+1]); the table at 0x6598e8 + h * 8 is the same array
        s32 *P = &A[(handle - 5) * 2];
        if (handle == 5) {
            if (A[1] + dy > A[5]) dy = A[5] - A[1];
            if (A[1] + dy > A[7]) dy = A[7] - A[1];
            if (A[0] + dx > A[2]) dx = A[2] - A[0];
        } else if (handle == 6) {
            if (A[3] + dy > A[5]) dy = A[5] - A[3];
            if (A[3] + dy > A[7]) dy = A[7] - A[3];
            if (A[2] + dx < A[0]) dx = A[0] - A[2];
        } else if (handle == 7) {
            if (A[5] + dy < A[1]) dy = A[1] - A[5];
            if (A[5] + dy < A[3]) dy = A[3] - A[5];
            if (A[4] + dx < A[6]) dx = A[6] - A[4];
        } else {
            if (A[7] + dy < A[1]) dy = A[1] - A[7];
            if (A[7] + dy < A[3]) dy = A[3] - A[7];
            if (A[6] + dx > A[4]) dx = A[4] - A[6];
        }
        obj->anchors[handle - 5][0] = P[0] + dx;
        obj->anchors[handle - 5][1] = P[1] + dy;
        break;
    }
    case 9:
    case 10:
        if (handle == 9) {
            obj->rect.x = R[0] + dx;
            obj->rect.y = R[1] + dy;
        }
        for (s32 i = 0; i < 4; i++) {
            obj->anchors[i][0] = A[i * 2] + dx;
            obj->anchors[i][1] = A[i * 2 + 1] + dy;
        }
        break;
    }
}
RE_HOOK(0x004EFA38, FettObject_ResizeDrag);

RE_FUNC(0x004EF6DB, FettObject *, __cdecl, FettObject_NthBySelection, (s32 index, s32 selected));

// 004ef74b: "Select Object" list: with `select` set it lists the objects that are not selected (flag 4) and selects the chosen one,
// otherwise it lists the selected ones and deselects the chosen one. The chosen object is relaid out with (ticks, invalidate).
void __cdecl FettObject_SelectObjectDialog_f74b(s32 ticks, s32 invalidate, s32 select)
{
    typedef s32(__cdecl * ChooseFn)(void *, const char *, s32, s32, s32 *, void *);
    s32 count = 0;
    s32 value;
    RE_GLOBAL(0x00659908, s32) = (select == 0);
    for (FettObject *o = ((FettObject *)g_fettObjList.first); o != ((FettObject *)&g_fettObjList.last); o = (FettObject *)o->node.succ)
        if ((RE_GLOBAL(0x00659908, s32) == 0) == !(o->flags & 4))
            count++;
    if (count == 0)
        return;
    if (((ChooseFn)((void **)g_fettGui)[0x94 / 4])(0, "^f02Select Object", count, 1, &value, (void *)RE_CODE(0x004EF890)) != 0 || value < 0)
        return;
    FettObject *o = FettObject_NthBySelection(value, RE_GLOBAL(0x00659908, s32));
    if (o == 0)
        return;
    if (select != 0) {
        o->flags |= 4;
        g_hilite = o;
    } else {
        o->flags &= ~4u;
        if (g_hilite == o)
            g_hilite = 0;
    }
    FettObject_Relayout(o, ticks, invalidate, invalidate);
}
RE_HOOK(0x004EF74B, FettObject_SelectObjectDialog_f74b);
