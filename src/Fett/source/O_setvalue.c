// Fett/source/O_setvalue.c: SetValue class slots (vtbl +0x44) of the TEXT and GRAPHIC classes. Messages 1..8 set
// class state, 0x101 forces a relayout, 0x10c moves the object with an animation. Decompiled from ROGUE SQUADRON.EXE
// v1.0. See docs/fett.md.
#include "fett_classio.h"
#include "O_graphic.h"
#include "O_text.h"

RE_FUNC(0x004FCF16, void, __cdecl, FettText_Refresh_v, (FettObject *obj, s32 force));
RE_FUNC(0x004FF910, void, __cdecl, FettGraphic_Refresh_v, (FettObject *obj, s32 force));
RE_FUNC(0x005017BC, void, __cdecl, FettGraphic_Load_v, (FettObject *obj, const char *dir, const char *name, s32 mode));
RE_FUNC(0x00504529, void, __cdecl, dbs_DatabaseClose_v, (void *db));
RE_FUNC(0x0059EFB0, s32, __cdecl, Crt_Stricmp_v, (const char *a, const char *b));
RE_FUNC(0x0059ED00, s32, __cdecl, Crt_Strlen_v, (const char *s));
RE_FUNC(0x004EC133, s32, __cdecl, FettApi_GetTime_v, (void));
RE_VAR(0x00708620, void* *, g_frameSvc);

// 004fec9e: TEXT SetValue. 1 = database reference (dir a, name b, record c, field d; sets option 0x80), 2 = literal text a
// (copied to `source`), 3 = alphaTo, 4 = drop the text, 5 = alignment (1 centred, 2 right), 6 = font.
s32 __cdecl FettText_SetValue(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d)
{
    FettText *self = (FettText *)obj;
    const char *str = Clami_PointerOfValue(a), *str2 = Clami_PointerOfValue(b);   // the messages 1 and 2
    switch (msg) {
    case 1:
        self->options |= 0x80;
        if (str != self->dbDir && str2 != self->dbName) {
            if (strcmp(self->dbDir, str) != 0 || strcmp(self->dbName, str2) != 0) {
                if (self->db != 0) {
                    dbs_DatabaseClose_v(self->db);
                    self->db = 0;
                }
                Crt_Strcpy(self->dbDir, str);
                Crt_Strcpy(self->dbName, str2);
            }
        }
        if (self->db == 0 || self->dbRecord != c || self->dbField != d) {
            self->dbRecord = c;
            self->dbField = d;
            FettText_Refresh_v(obj, 1);
        }
        break;
    case 2:
        self->options &= ~0x80;
        if (self->source != 0) {
            if (self->source != 0)
                g_fettMem->Free(self->source, STR(RE_ADDR(0x00617730)), 0x4fb);
            self->source = 0;
        }
        self->source = g_fettMem->Alloc(Crt_Strlen_v(str) + 1, STR(RE_ADDR(0x00617758)), 0x4fd);
        if (self->source != 0)
            Crt_Strcpy(self->source, str);
        FettText_Refresh_v(obj, 1);
        break;
    case 4:
        self->options &= ~0x80;
        if (self->source != 0) {
            if (self->source != 0)
                g_fettMem->Free(self->source, STR(RE_ADDR(0x00617780)), 0x50b);
            self->source = 0;
        }
        FettText_Refresh_v(obj, 1);
        break;
    case 5:
        self->laidOut = 0;
        self->options &= ~3;
        if (a == 1)
            self->options |= 2;
        else if (a == 2)
            self->options |= 1;
        break;
    case 3:
        self->alphaTo = a;
        self->laidOut = 0;
        break;
    case 6:
        if (self->font != a) {
            self->laidOut = 0;
            self->font = a;
            FettText_Refresh_v(obj, 0);
        }
        break;
    case 0x101:
        FettText_Refresh_v(obj, 0);
        break;
    case 0x10c:
        self->slideX = obj->rect.x - a;
        self->slideY = obj->rect.y - b;
        obj->rect.x = a;
        obj->rect.y = b;
        obj->animStart = FettApi_GetTime_v() + c;
        obj->animLength = d;
        self->laidOut = 0;
        break;
    }
    return 0;
}
RE_HOOK(0x004FEC9E, FettText_SetValue);

// 005026e5: GRAPHIC SetValue. 1 = file (dir a, name b; c != 0 -> mode 1 else 2), 2 = paletteLevelA / B, 3 = frame,
// 4 = free the image, 5 = alphaTo, 6 = options (1 -> 8, 2 -> 0x10, 4 -> 0x20), 7 = copy another graphic
// object (a) relative to this one's position, 8 = crop.
s32 __cdecl FettGraphic_SetValue(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d)
{
    FettGraphic *self = (FettGraphic *)obj;
    const char *dir = Clami_PointerOfValue(a), *file = Clami_PointerOfValue(b);   // message 1
    switch (msg) {
    case 1:
        if (Crt_Stricmp_v(dir, self->dir) != 0 || Crt_Stricmp_v(file, self->file) != 0)
            FettGraphic_Load_v(obj, dir, file, c != 0 ? 1 : 2);
        self->laidOut = 0;
        break;
    case 7: {
        if (a != 0) {
            FettGraphic *o = Clami_PointerOfValue(a);
            obj->rect.w = o->base.rect.w;
            obj->rect.h = o->base.rect.h;
            for (s32 i = 0; i < 4; i++)
                obj->anchors[i][0] = o->base.anchors[i][0] + obj->rect.x - o->base.rect.x;
            for (s32 i = 0; i < 4; i++)
                obj->anchors[i][1] = o->base.anchors[i][1] + obj->rect.y - o->base.rect.y;
            obj->borderWidth = o->base.borderWidth;
            obj->borderGap = o->base.borderGap;
            obj->borderColor = o->base.borderColor;
            obj->color = o->base.color;
            obj->backColor = o->base.backColor;
            obj->animStart = o->base.animStart;
            obj->animLength = o->base.animLength;
            obj->animEaseIn = o->base.animEaseIn;
            obj->animEaseOut = o->base.animEaseOut;
            obj->mode = o->base.mode;
            obj->sound = o->base.sound;
            obj->unrolloverSound = o->base.unrolloverSound;
            self->crop = o->crop;
            self->imageWidth = o->imageWidth;
            self->imageHeight = o->imageHeight;
            Crt_Strcpy(self->dir, o->dir);
            Crt_Strcpy(self->file, o->file);
            self->frame = o->frame;
            self->backward = o->backward;
            self->held = o->held;
            self->lastTicks = o->lastTicks;
            self->frameTime = o->frameTime;
            self->animMode = o->animMode;
            self->framesPerSecond = o->framesPerSecond;
            self->holdEnd = o->holdEnd;
            self->holdStart = o->holdStart;
            self->slideX = o->slideX;
            self->slideY = o->slideY;
            self->alphaFrom = o->alphaFrom;
            self->alphaTo = o->alphaTo;
            self->paletteLevelA = o->paletteLevelA;
            self->paletteLevelB = o->paletteLevelB;
            self->transparentIndex = o->transparentIndex;
            self->options = o->options;
            FettGraphic_Load_v(obj, self->dir, self->file, 0);
        }
        self->laidOut = 0;
        break;
    }
    case 3:
        if (self->frame != a) {
            self->frame = a;
            self->laidOut = 0;
        }
        break;
    case 4:
        if (self->frames != 0)
            ((void(__cdecl *)(void **))g_frameSvc[1])(&self->frames);
        self->laidOut = 0;
        break;
    case 2:
        self->paletteLevelA = a;
        self->paletteLevelB = b;
        FettGraphic_Refresh_v(obj, 1);
        break;
    case 5:
        self->alphaTo = a;
        self->laidOut = 0;
        break;
    case 6: {
        s32 old = self->options;
        if (a & 1)
            self->options |= 8;
        else
            self->options &= ~8;
        if (a & 2)
            self->options |= 0x10;
        else
            self->options &= ~0x10;
        if (a & 4)
            self->options |= 0x20;
        else
            self->options &= ~0x20;
        if (old != self->options)
            FettGraphic_Refresh_v(obj, 1);
        break;
    }
    case 8:
        self->crop.x = a;
        self->crop.y = b;
        if (c > 0)
            self->crop.w = c;
        if (d > 0)
            self->crop.h = d;
        self->laidOut = 0;
        break;
    case 0x10c:
        self->slideX = obj->rect.x - a;
        self->slideY = obj->rect.y - b;
        obj->rect.x = a;
        obj->rect.y = b;
        obj->animStart = FettApi_GetTime_v() + c;
        obj->animLength = d;
        self->laidOut = 0;
        break;
    }
    return 0;
}
RE_HOOK(0x005026E5, FettGraphic_SetValue);
