// Fett/source/O_map.c (assert path): the MAPNODE and NAVMAP classes. Create, Destroy and the script
// text reader/writer of both.
// MAPNODE: a named point on the navigation map (list 0x66c530, count 0x66c564). NAVMAP: the view of them around
// one node (list 0x66c550, count 0x66c330). Structs in O_map.h.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"
#include "O_map.h"

void __cdecl LecList_Insert(LecNode *node, LecNode *ref, s32 before);
void __cdecl LecList_Remove(LecNode *node);

RE_FUNC(0x004ECC05, void, __cdecl, FettObject_Destroy, (FettObject * obj));
RE_FUNC(0x004F1E90, s32, __cdecl, FettObject_Fn4f1e90, (void));
RE_FUNC(0x004F1EA7, void, __cdecl, FettObject_Fn4f1ea7, (s32 handle));
RE_FUNC(0x004F9B1F, void, __cdecl, FettRadio_Fn4f9b1f, (FettObject * obj));

#define g_mapScriptLine RE_ARRAY(0x0066C338, char)
#define g_navScriptLine RE_ARRAY(0x0066AFA8, char)
#define MAPNODE_LIST ((LecNode *)&g_mapNodeList)
#define MAPNODE_FIRST g_mapNodeList.first   // list head's successor
#define MAPNODE_END ((LecNode *)&g_mapNodeList.last)
#define NAVMAP_LIST ((LecNode *)&g_navmapList)
#define g_mapNodeCount RE_GLOBAL(0x0066C564, s32)
#define g_navMapCount RE_GLOBAL(0x0066C330, s32)

// 004f5cdc
s32 __cdecl FettMapNode_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, sizeof(FettMapNode), RE_ADDR(0x006131F8), 0xfa);
    if (r != 0)
        return r;
    FettMapNode *self = (FettMapNode *)*out;
    self->labelColor = RE_GLOBAL(0x0061307C, s32);
    self->lineColor = RE_GLOBAL(0x00613084, s32);
    self->nodeColor = RE_GLOBAL(0x00613080, s32);
    self->radius = 3;
    Crt_Strcpy(self->title, "Node");
    LecList_Insert(&self->mapLink, MAPNODE_LIST, 0);
    self->labelX = RE_GLOBAL(0x0066C6A4, s32);
    self->labelY = RE_GLOBAL(0x0066C6A8, s32);
    if (RE_GLOBAL(0x0066C6A0, s32) == 1)
        self->options |= 2;
    else if (RE_GLOBAL(0x0066C6A0, s32) == 2)
        self->options |= 1;
    g_mapNodeCount++;
    return 0;
}
RE_HOOK(0x004F5CDC, FettMapNode_Create);

// 004f5e11
void __cdecl FettMapNode_Destroy(FettObject **obj)
{
    FettMapNode *self = (FettMapNode *)*obj;
    if (obj == 0) {
        Insane_ErrorPrintf("%s line %d: Free Null handle.", "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c", 0x123);
    } else if (self == 0) {
        Insane_ErrorPrintf("%s line %d: Free Null object.", "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c", 0x124);
    } else {
        LecList_Remove(&self->mapLink);
        g_mapNodeCount--;
        if (*obj != 0)
            g_fettMem->Free(*obj, "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c", 0x12a);
        *obj = 0;
    }
}
RE_HOOK(0x004F5E11, FettMapNode_Destroy);

// 004f5eab: title, alias, options and colours, radius and label position, 3 skipped lines, link count, links.
s32 __cdecl FettMapNode_ReadScript(void *file, FettObject *obj)
{
    FettMapNode *self = (FettMapNode *)obj;
    g_fettFile->Gets(file, g_mapScriptLine, 0xc7);
    FettDb_ReadRecordRef(self->title, g_mapScriptLine);
    g_fettFile->Gets(file, g_mapScriptLine, 0x4f);
    FettDb_ReadRecordRef(self->alias, g_mapScriptLine);
    g_fettFile->Gets(file, g_mapScriptLine, 0xc7);
    Crt_Sscanf(g_mapScriptLine, "%ld %lx %lx %lx", &self->options, &self->labelColor, &self->nodeColor,
               &self->lineColor);
    g_fettFile->Gets(file, g_mapScriptLine, 0x4f);
    Crt_Sscanf(g_mapScriptLine, "%d %d %d", &self->radius, &self->labelX, &self->labelY);
    g_fettFile->Gets(file, g_mapScriptLine, 0x4f);
    g_fettFile->Gets(file, g_mapScriptLine, 0x4f);
    g_fettFile->Gets(file, g_mapScriptLine, 0x4f);
    g_fettFile->Gets(file, g_mapScriptLine, 0x4f);
    Crt_Sscanf(g_mapScriptLine, "%d", &self->linkCount);
    for (s32 i = 0; i < self->linkCount; i++) {
        g_fettFile->Gets(file, g_mapScriptLine, 0x4f);
        FettDb_ReadRecordRef(self->linkNames[i], g_mapScriptLine);
    }
    return 0;
}
RE_HOOK(0x004F5EAB, FettMapNode_ReadScript);

// 004f6080
s32 __cdecl FettMapNode_WriteScript(void *file, FettObject *obj, s32 indent)
{
    FettMapNode *self = (FettMapNode *)obj;
    char pad[80];
    FettClassIndent(pad, indent, STR(RE_ADDR(0x00613300)));
    g_fettFile->Printf(file, "%s   %s\n", pad, self->title);
    g_fettFile->Printf(file, "%s   %s\n", pad, self->alias);
    g_fettFile->Printf(file, "%s   %ld %lx %lx %lx\n", pad, self->options, self->labelColor, self->nodeColor,
                       self->lineColor);
    g_fettFile->Printf(file, "%s   %d %d %d\n", pad, self->radius, self->labelX, self->labelY);
    g_fettFile->Printf(file, "%s   0\n", pad);
    g_fettFile->Printf(file, "%s    \n", pad);
    g_fettFile->Printf(file, "%s    \n", pad);
    g_fettFile->Printf(file, "%s   %d\n", pad, self->linkCount);
    for (s32 i = 0; i < self->linkCount; i++)
        g_fettFile->Printf(file, "%s   %s\n", pad, self->linkNames[i]);
    return 0;
}
RE_HOOK(0x004F6080, FettMapNode_WriteScript);

// 004f76ca: centres the map on the first mapnode and marks every mapnode (object flag 1, laidOut cleared).
s32 __cdecl FettNavMap_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, sizeof(FettNavMap), RE_ADDR(0x006134F8), 0x400);
    if (r != 0)
        return r;
    FettNavMap *self = (FettNavMap *)*out;
    LecList_Insert(&self->navLink, NAVMAP_LIST, 0);
    g_navMapCount++;
    self->labelColor = (s32)0xffa0a0a0;
    self->centerLabelColor = (s32)0xffffffff;
    self->lineColor = (s32)0xff0000b4;
    self->nodeColor = (s32)0xff803c3c;
    self->centerNodeColor = (s32)0xffff7878;
    self->linkHandle = FettObject_Fn4f1e90();
    if (g_mapNodeCount != 0) {
        FettMapNode *first = MAPNODE_OF(MAPNODE_FIRST);
        self->centerX = first->base.rect.x + first->base.rect.w / 2;
        self->centerY = first->base.rect.y + first->base.rect.h / 2;
        Crt_Strcpy(self->centerName, first->title);
        for (LecNode *n = MAPNODE_FIRST; n != MAPNODE_END; n = n->succ) {
            FettMapNode *m = MAPNODE_OF(n);
            m->base.flags |= 1;
            m->laidOut = 0;
        }
    }
    return 0;
}
RE_HOOK(0x004F76CA, FettNavMap_Create);

// 004f7875: the last navmap takes all mapnodes with it.
void __cdecl FettNavMap_Destroy(FettObject **obj)
{
    FettNavMap *self = (FettNavMap *)*obj;
    if (obj == 0) {
        Insane_ErrorPrintf("%s line %d: Free Null handle.", "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c", 0x437);
    } else if (self == 0) {
        Insane_ErrorPrintf("%s line %d: Free Null object.", "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c", 0x438);
    } else {
        if (self->linkHandle != 0)
            FettObject_Fn4f1ea7(self->linkHandle);
        LecList_Remove(&self->navLink);
        g_navMapCount--;
        if (g_navMapCount == 0) {
            for (LecNode *n = MAPNODE_FIRST; n != MAPNODE_END; n = MAPNODE_FIRST)
                FettObject_Destroy(&MAPNODE_OF(n)->base);
        }
        if (*obj != 0)
            g_fettMem->Free(*obj, "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c", 0x44e);
        *obj = 0;
    }
}
RE_HOOK(0x004F7875, FettNavMap_Destroy);

// 004f797e: centre, colours, slide and opacity (alphaFrom and alphaTo both 0 become 255), dir, file and
// centerName, then loads the view with the nodes.
s32 __cdecl FettNavMap_ReadScript(void *file, FettObject *obj)
{
    FettNavMap *self = (FettNavMap *)obj;
    g_fettFile->Gets(file, g_navScriptLine, 0x4f);
    Crt_Sscanf(g_navScriptLine, "%d %d %d", &self->centerX, &self->centerY, &self->unk_358);
    g_fettFile->Gets(file, g_navScriptLine, 0x4f);
    Crt_Sscanf(g_navScriptLine, "%ld %lx %lx %lx %lx %lx", &self->unk_34c, &self->labelColor, &self->centerLabelColor,
               &self->nodeColor, &self->centerNodeColor, &self->lineColor);
    g_fettFile->Gets(file, g_navScriptLine, 0x4f);
    Crt_Sscanf(g_navScriptLine, "%d %d %d %d", &self->slideX, &self->slideY, &self->alphaFrom,
               &self->alphaTo);
    if (self->alphaFrom == 0 && self->alphaTo == 0) {
        self->alphaTo = 0xff;
        self->alphaFrom = 0xff;
    }
    g_fettFile->Gets(file, g_navScriptLine, 0x4f);
    FettDb_ReadRecordRef(self->dir, FettSkipTokens(g_navScriptLine, 0));
    g_fettFile->Gets(file, g_navScriptLine, 0x4f);
    FettDb_ReadRecordRef(self->file, FettSkipTokens(g_navScriptLine, 0));
    g_fettFile->Gets(file, g_navScriptLine, 0x4f);
    FettDb_ReadRecordRef(self->centerName, FettSkipTokens(g_navScriptLine, 0));
    FettRadio_Fn4f9b1f(obj);
    return 0;
}
RE_HOOK(0x004F797E, FettNavMap_ReadScript);

// 004f7b6f
s32 __cdecl FettNavMap_WriteScript(void *file, FettObject *obj, s32 indent)
{
    FettNavMap *self = (FettNavMap *)obj;
    char pad[80];
    FettClassIndent(pad, indent, STR(RE_ADDR(0x00613608)));
    g_fettFile->Printf(file, "%s   %d %d %d\n", pad, self->centerX, self->centerY, self->unk_358);
    g_fettFile->Printf(file, "%s   %ld %lx %lx %lx %lx %lx\n", pad, self->unk_34c, self->labelColor,
                       self->centerLabelColor, self->nodeColor, self->centerNodeColor, self->lineColor);
    g_fettFile->Printf(file, "%s   %d %d %d %d\n", pad, self->slideX, self->slideY, self->alphaFrom,
                       self->alphaTo);
    g_fettFile->Printf(file, "%s   %s\n", pad, self->dir);
    g_fettFile->Printf(file, "%s   %s\n", pad, self->file);
    g_fettFile->Printf(file, "%s   %s\n", pad, self->centerName);
    return 0;
}
RE_HOOK(0x004F7B6F, FettNavMap_WriteScript);

RE_FUNC(0x0059EFB0, s32, __cdecl, Crt_Stricmp_m, (const char *a, const char *b));

// 004f6251: MAPNODE refresh. Forces the node to a 20x20 square around its centre, then (re)resolves its
// link names: for every entry of linkNames it finds the
// mapnode with that name, stores that node's centre and makes sure the other node links back (the
// reverse entry gets this node's centre). An entry whose node does not exist is deleted.
// QUIRK kept: the delete shifts the entries of the LAST node the list scan looked at (`other`), not of `obj`,
// using the count of `obj`. The original leaves `other` uninitialised when the list is empty (cannot happen:
// obj itself is in the list).
void __cdecl FettMapNode_Refresh(FettObject *obj, s32 force)
{
    FettMapNode *self = (FettMapNode *)obj;
    self->laidOut = 0;
    if (obj->rect.w != 0x14 || obj->rect.h != 0x14) {
        obj->rect.x = obj->rect.x + obj->rect.w / 2 - 10;
        obj->rect.y = obj->rect.y + obj->rect.h / 2 - 10;
        obj->rect.w = 0x14;
        obj->rect.h = 0x14;
    }
    obj->flags |= 0x40;
    if (g_navMapCount != 0)
        obj->flags |= 0x1 | 0x100 | 0x80;
    else
        obj->flags &= ~(0x1u | 0x100u | 0x80u);

#ifdef RE_FIXES
    FettMapNode *other = 0;
#else
    FettMapNode *other;   // unset when the list is empty, which cannot happen: obj is in it
#endif
    for (s32 i = 0; i < self->linkCount; i++) {
        self->linkX[i] = -1;
        self->linkY[i] = -1;
        LecNode *node;
        for (node = MAPNODE_FIRST; node != MAPNODE_END; node = node->succ) {
            other = MAPNODE_OF(node);
            if (other == self || Crt_Stricmp_m(other->title, self->linkNames[i]) != 0)
                continue;
            other->laidOut = 0;
            self->linkX[i] = other->base.rect.x + other->base.rect.w / 2;
            self->linkY[i] = other->base.rect.y + other->base.rect.h / 2;
            s32 j;
            for (j = 0; j < other->linkCount; j++) {
                if (Crt_Stricmp_m(self->title, other->linkNames[j]) == 0) {
                    other->linkX[j] = obj->rect.x + obj->rect.w / 2;
                    other->linkY[j] = obj->rect.y + obj->rect.h / 2;
                    break;
                }
            }
            if (j >= other->linkCount && other->linkCount < MAPNODE_MAX_LINKS) {
                s32 n = other->linkCount;
                Crt_Strcpy(other->linkNames[n], self->title);
                other->linkX[n] = obj->rect.x + obj->rect.w / 2;
                other->linkY[n] = obj->rect.y + obj->rect.h / 2;
                other->linkCount = n + 1;
            }
            break;
        }
        if (node == MAPNODE_END) {
            // no node of that name: drop the entry
            self->linkCount--;
#ifdef RE_FIXES
            if (other != 0)
#endif
            for (s32 j = i; j < self->linkCount; j++) {
                Crt_Strcpy(other->linkNames[j], other->linkNames[j + 1]);
                other->linkX[j] = other->linkX[j + 1];
                other->linkY[j] = other->linkY[j + 1];
            }
            i--;
        }
    }
}
RE_HOOK(0x004F6251, FettMapNode_Refresh);

RE_FUNC(0x005508FB, s32, __cdecl, Rect_Contains_m, (const InsaneRect *r, s32 x, s32 y));
RE_FUNC(0x0059ED00, s32, __cdecl, Crt_Strlen_m, (const char *s));
RE_FUNC(0x004F1DA8, s32, __cdecl, FettLink_AddLocal,
        (const char *text, s32 textLen, const char *tag, s32 tagLen, s32 x, s32 y, s32 handle, FettObject *node));

// 004f7cfc: NAVMAP refresh. Marks the mapnodes relative to the map's centre node (centerName): option 0x100 =
// the centre node itself (its centre goes to centerX / centerY), 0x400 = a node linked to it, 0x200 = a node that
// lies inside the map's view rectangle (the map size halved, around the centre). Registers the names of the
// centre node and of the linked nodes as local "~CODE" links on the map's link handle.
void __cdecl FettNavMap_Refresh(FettObject *obj, s32 force)
{
    FettNavMap *self = (FettNavMap *)obj;
    if (self->linkHandle != 0)
        FettObject_Fn4f1ea7(self->linkHandle);

    LecNode *node;
    FettMapNode *other = 0;
    for (node = MAPNODE_FIRST; node != MAPNODE_END; node = node->succ) {
        other = MAPNODE_OF(node);
        other->options &= ~0x700;
    }
    for (node = MAPNODE_FIRST; node != MAPNODE_END; node = node->succ) {
        other = MAPNODE_OF(node);
        if (self->centerName[0] == 0)
            continue;
        if (Crt_Stricmp_m(self->centerName, other->title) == 0) {
            other->options |= 0x100;
            self->centerX = other->base.rect.x + other->base.rect.w / 2;
            self->centerY = other->base.rect.y + other->base.rect.h / 2;
        }
        for (s32 i = 0; i < other->linkCount; i++) {
            if (Crt_Stricmp_m(self->centerName, other->linkNames[i]) != 0)
                continue;
            const char *tag = STR(RE_ADDR(0x00613674));   // "~CODE"
            other->options |= 0x400;
            if (other->alias[0] != 0)
                FettLink_AddLocal(other->alias, Crt_Strlen_m(other->alias), tag, Crt_Strlen_m(tag),
                                  self->labelColor, self->centerLabelColor, self->linkHandle, &other->base);
            FettLink_AddLocal(other->title, Crt_Strlen_m(other->title), tag, Crt_Strlen_m(tag),
                              self->labelColor, self->centerLabelColor, self->linkHandle, &other->base);
        }
    }

    InsaneRect view;
    view.w = (obj->rect.w << 8) / 0x200;
    view.h = (obj->rect.h << 8) / 0x200;
    view.x = self->centerX - view.w / 2;
    view.y = self->centerY - view.h / 2;
    for (node = MAPNODE_FIRST; node != MAPNODE_END; node = node->succ) {
        other = MAPNODE_OF(node);
        if (Rect_Contains_m(&view, other->base.rect.x + other->base.rect.w / 2, other->base.rect.y + other->base.rect.h / 2) != 0)
            other->options |= 0x200;
    }
    self->laidOut = 0;
}
RE_HOOK(0x004F7CFC, FettNavMap_Refresh);

RE_FUNC(0x0050306E, void, __cdecl, FettDirty_AddXYWH_m, (s32 x, s32 y, s32 w, s32 h));
RE_FUNC(0x004F220A, s32, __cdecl, FettObject_Fn4f220a, (s32 *out));   // returns [0x669a18]; fills *out from [0x669a1c]

// 004f803d: NAVMAP layout, same shape as the SCROLL one (laidOut, offsetX / offsetY, alpha, style)
// plus linkActive (the cursor is on one of its links); a change dirties old and new rects.
void __cdecl FettNavMap_Layout(FettObject *obj, s32 scale, s32 force)
{
    FettNavMap *self = (FettNavMap *)obj;
    s32 style = ((obj->flags & 4) != 0 ? 1 : 0) | ((obj->flags & 0x1000) != 0 ? 2 : 0);
    u8 level = (u8)(self->alphaFrom + ((scale * (self->alphaTo - self->alphaFrom)) >> 16));
    s32 same = self->linkHandle == FettObject_Fn4f220a(0);
    s32 x = self->slideX - ((scale * self->slideX) >> 16);
    s32 y = self->slideY - ((scale * self->slideY) >> 16);
    s32 grow = obj->borderWidth + obj->borderGap;

    if (self->laidOut == 0 || x != self->offsetX || y != self->offsetY || level != self->alpha ||
        ((style & 3) != (self->style & 3) && (obj->flags & 0xe00) == 0x600) || same != self->linkActive ||
        force != 0) {
        FettDirty_AddXYWH_m(obj->rect.x - grow + self->offsetX, obj->rect.y - grow + self->offsetY,
                            obj->rect.w + grow + grow, obj->rect.h + grow + grow);
        FettDirty_AddXYWH_m(obj->rect.x - grow + x, obj->rect.y - grow + y, obj->rect.w + grow + grow,
                            obj->rect.h + grow + grow);
        self->linkActive = same;
        self->laidOut = 1;
    }
    self->alpha = level;
    self->style = style;
    self->offsetX = x;
    self->offsetY = y;
}
RE_HOOK(0x004F803D, FettNavMap_Layout);

RE_FUNC(0x0050309C, void, __cdecl, FettDirty_Add_m, (InsaneRect *r));
RE_VAR(0x0070864C, void* *, g_inputSvc_m);  // [1](key) = key is down
RE_VAR_DEF(0x0070864C, 0x4, void* *, g_inputSvc_m);
#define g_guiSvc_m RE_VIEW(void* *, g_fettGui)
#define g_navKeysPrev RE_GLOBAL(0x0066AFA0, u32)

// 004f665c: MAPNODE layout (not while a navmap is active). In editor mode (flag 4) the keys 0x166 / 0x14d /
// 0x14b / 0x148 / 0x150 (bits 1, 2, 4, 8, 0x10 of the key mask) nudge labelX / labelY when the first key
// is held together with a direction and was not held with a direction last time. When the node is not marked up to
// date (laidOut) or the offset changed, dirties the node marker, the lines to its linked nodes and the label.
void __cdecl FettMapNode_Layout(FettObject *obj, s32 scale, s32 force)
{
    FettMapNode *self = (FettMapNode *)obj;
    if (g_navMapCount != 0)
        return;
    if ((obj->flags & 4) != 0) {
        u32 keys = 0;
        if (((s32(__cdecl *)(s32))g_inputSvc_m[1])(0x166) != 0)
            keys |= 1;
        if (((s32(__cdecl *)(s32))g_inputSvc_m[1])(0x14d) != 0)
            keys |= 2;
        if (((s32(__cdecl *)(s32))g_inputSvc_m[1])(0x14b) != 0)
            keys |= 4;
        if (((s32(__cdecl *)(s32))g_inputSvc_m[1])(0x148) != 0)
            keys |= 8;
        if (((s32(__cdecl *)(s32))g_inputSvc_m[1])(0x150) != 0)
            keys |= 0x10;
        if ((keys & 1) != 0 && (keys & 0x1e) != 0 && ((g_navKeysPrev & 1) == 0 || (g_navKeysPrev & 0x1e) == 0)) {
            if ((keys & 2) != 0)
                self->labelX++;
            if ((keys & 4) != 0)
                self->labelX--;
            if ((keys & 8) != 0)
                self->labelY--;
            if ((keys & 0x10) != 0)
                self->labelY++;
            force = 1;
        }
        g_navKeysPrev = keys;
    }
    if (self->laidOut != 0 && force == 0)
        return;

    s32 cx = obj->rect.x + obj->rect.w / 2, cy = obj->rect.y + obj->rect.h / 2;
    InsaneRect r;
    r.x = cx - self->radius - 1;
    r.y = cy - self->radius - 1;
    r.w = self->radius + self->radius + 2;
    r.h = self->radius + self->radius + 2;
    FettDirty_Add_m(&r);
    for (s32 i = 0; i < self->linkCount; i++) {
        s32 lx = self->linkX[i], ly = self->linkY[i];
        if (lx < 0 || ly < 0)
            continue;
        r.x = cx < lx ? cx : lx;
        r.y = cy < ly ? cy : ly;
        r.w = (cx - lx < 0 ? -(cx - lx) : cx - lx) + 1;
        r.h = (cy - ly < 0 ? -(cy - ly) : cy - ly) + 1;
        FettDirty_Add_m(&r);
    }
    r.x = cx + self->labelX;
    r.y = cy + self->labelY;
    r.w = ((s32(__cdecl *)(void *, const char *))g_fettTextSvc[2])(FETT_CURRENT_FONT, self->title) + 2;
    r.h = ((s32(__cdecl *)(void *, const char *))g_fettTextSvc[3])(FETT_CURRENT_FONT, self->title) + 2;
    if ((self->options & 1) != 0)
        r.x -= r.w;
    else if ((self->options & 2) != 0)
        r.x -= r.w / 2;
    FettDirty_Add_m(&r);
    self->laidOut = 1;
}
RE_HOOK(0x004F665C, FettMapNode_Layout);

RE_FUNC(0x005309E0, void, __cdecl, Bitmap_DrawLine_m, (InsaneBitmap *bm, InsaneRect *clip, s32 x0, s32 y0, s32 x1, s32 y1, u32 color));
// 005323b0 is really a filled ellipse with 7 arguments (bitdraw.c names it Bitmap_FrameRectBevel, 8 parameters).
RE_FUNC(0x005323B0, void, __cdecl, Bitmap_FillEllipse_m, (InsaneBitmap *bm, InsaneRect *clip, s32 x0, s32 y0, s32 x1, s32 y1, u32 color));

// 004f6b3b: MAPNODE draw (not while a navmap is active): the lines to the linked nodes (lineColor), the node
// disc (radius, nodeColor) and the title at labelX / labelY (labelColor).
// Alignment of the title: option 2 = 1 (centred), else option 1 = 2, else 0.
s32 __cdecl FettMapNode_Draw(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b)
{
    FettMapNode *self = (FettMapNode *)obj;
    if (g_navMapCount != 0)
        return 0;
    s32 cx = obj->rect.x + obj->rect.w / 2, cy = obj->rect.y + obj->rect.h / 2;
    for (s32 i = 0; i < self->linkCount; i++) {
        if (self->linkX[i] >= 0 && self->linkY[i] >= 0)
            Bitmap_DrawLine_m(dst, clip, cx, cy, self->linkX[i], self->linkY[i], self->lineColor);
    }
    s32 radius = self->radius;
    Bitmap_FillEllipse_m(dst, clip, cx - radius, cy - radius, cx + radius, cy + radius, self->nodeColor);
    s32 align = (self->options & 2) != 0 ? 1 : ((self->options & 1) != 0 ? 2 : 0);
    ((FettDrawTextFn)g_fettTextSvc[6])(FETT_CURRENT_FONT, dst, clip, cx + self->labelX, cy + self->labelY, self->labelColor, 0, align,
                                     0, self->title);
    return 0;
}
RE_HOOK(0x004F6B3B, FettMapNode_Draw);

typedef s32(__cdecl *NavTextDrawFn)(void *font, InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, u32 color, s32 bg, s32 flags,
                                    InsaneRect *box, const char *text);
typedef void(__cdecl *NavTextPrintfFn)(void *font, InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, u32 color, s32 bg, s32 flags,
                                       InsaneRect *box, const char *fmt, ...);

// 004f82b7: NAVMAP draw. Shade and frame, then (in the editor, with flag 4 and the cursor keys pressed) scrolls the view
// (centerX / centerY), draws the links of the visible nodes (option 0x200) as lines, the nodes as filled circles, clamps the labels of nodes that are outside the view to the border with
// an arrow character (option 0x400, glyphs 0x1b..0x1e / 0x20) and finally prints the labels, sorted by height and pushed
// apart by 10 pixels so they do not overlap. Everything is placed with a scale of 2 (view units -> pixels).
// As in the original, the clip rectangle is only computed when `clip` is given (without a clip it stays uninitialised).
s32 __cdecl FettNavMap_Draw(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b)
{
    FettNavMap *self = (FettNavMap *)obj;
    InsaneRect R;
    const char *selected = 0;
    if (clip != 0) {
        s32 grow = obj->borderGap + obj->borderWidth;
        R.x = obj->rect.x - grow + self->offsetX;
        R.y = obj->rect.y - grow + self->offsetY;
        R.w = obj->rect.w + grow * 2;
        R.h = obj->rect.h + grow * 2;
        if (Fett_RectIntersect(&R, &R, clip) != 0)
            return 0;
    }
    Fett_DrawShade(obj, dst, &R, obj->rect.x + self->offsetX, obj->rect.y + self->offsetY, obj->rect.w, obj->rect.h,
                   ((u32)self->alpha * (u8)((u32)obj->backColor >> 24)) >> 8);
    Fett_DrawEditorFrame(obj, dst, &R, obj->rect.x + self->offsetX, obj->rect.y + self->offsetY, obj->rect.w,
                         obj->rect.h, ((u32)self->alpha * (u8)((u32)obj->borderColor >> 24)) >> 8);
    clip = &R;
    if (b != 0 && (obj->flags & 4) != 0) {
        if (((s32(__cdecl *)(s32))g_inputSvc_m[1])(0x14d) != 0)
            self->centerX++;
        if (((s32(__cdecl *)(s32))g_inputSvc_m[1])(0x14b) != 0)
            self->centerX--;
        if (((s32(__cdecl *)(s32))g_inputSvc_m[1])(0x148) != 0)
            self->centerY--;
        if (((s32(__cdecl *)(s32))g_inputSvc_m[1])(0x150) != 0)
            self->centerY++;
        self->laidOut = 0;
    }
    InsaneRect L = obj->rect;    // box of the arrow glyphs
    InsaneRect T = obj->rect;    // box of the labels
    L.w += 8;
    L.h += 12;
    if (T.w > 0x10 && T.h > 0x10) {
        T.x += 8;
        T.y += 8;
        T.w -= 0x10;
        T.h -= 9;
    }
    T.x += self->offsetX;
    T.y += self->offsetY;
    L.x += self->offsetX;
    L.y += self->offsetY;

    // screen position (in the object) of a view coordinate
#define NAV_X(v) (((v) - self->centerX) * 2 + obj->rect.x + obj->rect.w / 2 + self->offsetX)
#define NAV_Y(v) (((v) - self->centerY) * 2 + obj->rect.y + obj->rect.h / 2 + self->offsetY)
    LecNode *node;
    FettMapNode *other;
    for (node = MAPNODE_FIRST; node != MAPNODE_END; node = node->succ) {
        other = MAPNODE_OF(node);
        if ((other->options & 0x200) == 0)
            continue;
        s32 cx = NAV_X(other->base.rect.x + other->base.rect.w / 2);
        s32 cy = NAV_Y(other->base.rect.y + other->base.rect.h / 2);
        for (s32 i = 0; i < other->linkCount; i++) {
            if (other->linkX[i] < 0 || other->linkY[i] < 0)
                continue;
            Bitmap_DrawLine_m(dst, clip, cx, cy, NAV_X(other->linkX[i]), NAV_Y(other->linkY[i]),
                              self->lineColor);
        }
    }
    for (node = MAPNODE_FIRST; node != MAPNODE_END; node = node->succ) {
        other = MAPNODE_OF(node);
        if ((other->options & 0x200) == 0)
            continue;
        s32 cx = NAV_X(other->base.rect.x + other->base.rect.w / 2);
        s32 cy = NAV_Y(other->base.rect.y + other->base.rect.h / 2);
        s32 r = other->radius;
        Bitmap_FillEllipse_m(dst, clip, cx - r, cy - r, cx + r, cy + r,
                             (other->options & 0x100) != 0 ? self->centerNodeColor : self->nodeColor);
    }

    // collect the labels
    s32 n = 0;
    s32 lblX[50], lblY[50], P[50];
    const char *lblText[50];
    for (node = MAPNODE_FIRST; node != MAPNODE_END; node = node->succ) {
        other = MAPNODE_OF(node);
        if ((other->options & 0x200) != 0 && n < 0x32) {
            lblX[n] = NAV_X(other->base.rect.x + other->base.rect.w / 2);
            lblY[n] = NAV_Y(other->base.rect.y + other->base.rect.h / 2) - 0xf;
            lblText[n] = other->title;
            if ((other->options & 0x100) != 0)
                selected = lblText[n];
            n++;
        } else if ((other->options & 0x400) != 0) {
            // node outside the view: pinned to the border, drawn as an arrow glyph pointing at it
            s32 glyph = 0x20;
            s32 px = NAV_X(other->base.rect.x + other->base.rect.w / 2);
            s32 py = NAV_Y(other->base.rect.y + other->base.rect.h / 2);
            s32 cx0 = obj->rect.x + obj->rect.w / 2 + self->offsetX;
            s32 cy0 = obj->rect.y + obj->rect.h / 2 + self->offsetY;
            if (px < obj->rect.x + self->offsetX) {
                py = cy0 + (py - cy0) * (obj->rect.x - cx0 + self->offsetX) / (px - cx0);
                px = obj->rect.x + self->offsetX;
                glyph = 0x1d;
            } else if (px > obj->rect.x + obj->rect.w + self->offsetX) {
                py = cy0 + (py - cy0) * (obj->rect.x + obj->rect.w - cx0 + self->offsetX) / (px - cx0);
                px = obj->rect.x + obj->rect.w + self->offsetX;
                glyph = 0x1e;
            }
            if (py < obj->rect.y + self->offsetY) {
                px = cx0 + (px - cx0) * (obj->rect.y - cy0 + self->offsetY) / (py - cy0);
                py = obj->rect.y + self->offsetY;
                glyph = 0x1b;
            } else if (py > obj->rect.y + obj->rect.h + self->offsetY) {
                px = cx0 + (px - cx0) * (obj->rect.y + obj->rect.h - cy0 + self->offsetY) / (py - cy0);
                py = obj->rect.y + obj->rect.h + self->offsetY;
                glyph = 0x1c;
            }
            void *font = ((void *(__cdecl *)(void))g_guiSvc_m[0xc / 4])();
            ((NavTextPrintfFn)g_fettTextSvc[0x1c / 4])(font, dst, clip, px, py, self->labelColor, 0, 4, &L, "%c", glyph);
            if (n < 0x32) {
                lblX[n] = px;
                lblY[n] = py + 3;
                lblText[n] = other->alias[0] != 0 ? other->alias : other->title;
                n++;
            }
        }
    }
    // sort by height
    for (s32 swapped = 1; swapped != 0;) {
        swapped = 0;
        for (s32 i = 0; i < n - 1; i++) {
            if (lblY[i] > lblY[i + 1]) {
                const char *t = lblText[i];
                lblText[i] = lblText[i + 1];
                lblText[i + 1] = t;
                s32 tx = lblX[i];
                lblX[i] = lblX[i + 1];
                lblX[i + 1] = tx;
                s32 ty = lblY[i];
                lblY[i] = lblY[i + 1];
                lblY[i + 1] = ty;
                swapped = 1;
            }
        }
    }
    for (s32 i = 0; i < n; i++) {
        s32 hi = T.y + T.h - 0xe;
        lblY[i] = lblY[i] > hi ? hi : (lblY[i] < T.y ? T.y : lblY[i]);
    }
    // spread the labels: P[i] = their final y, at least 10 apart
    for (s32 i = 0; i < n; i++)
        P[i] = T.y + i * 10;
    if (n != 0 && lblY[n - 1] > P[n - 1])
        P[n - 1] = lblY[n - 1];
    for (s32 i = n - 2; i >= 0; i--) {
        if (lblY[i] > P[i])
            P[i] = lblY[i] < P[i + 1] - 10 ? lblY[i] : P[i + 1] - 10;
    }
    for (s32 i = 0; i < n; i++) {
        u32 color = lblText[i] == selected ? self->centerLabelColor : self->labelColor;
        ((NavTextDrawFn)g_fettTextSvc[6])(FETT_CURRENT_FONT, dst, clip, lblX[i], P[i], color, 0, 5, &T, lblText[i]);
    }
#undef NAV_X
#undef NAV_Y
    return 0;
}
RE_HOOK(0x004F82B7, FettNavMap_Draw);
