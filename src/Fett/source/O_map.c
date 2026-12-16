// Fett/source/O_map.c (assert path): the MAPNODE and NAVMAP classes. Create, Destroy and the script
// text reader/writer of both.
// MAPNODE (0x450 bytes): a named point on the navigation map. LecNode at +0x1e0 links it into the
// mapnode list (0x66c530, count 0x66c564); name +0x1e8, name2 +0x21a, +0x24c flags, +0x250/0x254/0x258
// colours, +0x25c..0x264 ints, +0x278 entry count, 50 byte text entries from +0x27c.
// NAVMAP (0x378 bytes): LecNode at +0x1e0 (list 0x66c550, count 0x66c330); +0x2f0 centre node name,
// +0x324..0x334 colours, +0x33c..0x348 and +0x350..0x358 ints, +0x360 a handle from 004f1e90.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

void __cdecl LecList_Insert(LecNode *node, LecNode *ref, s32 before);
void __cdecl LecList_Remove(LecNode *node);

RE_FUNC(0x004ECC05, void, __cdecl, FettObject_Destroy, (FettObject * obj));
RE_FUNC(0x004F1E90, s32, __cdecl, FettObject_Fn4f1e90, (void));
RE_FUNC(0x004F1EA7, void, __cdecl, FettObject_Fn4f1ea7, (s32 handle));
RE_FUNC(0x004F9B1F, void, __cdecl, FettRadio_Fn4f9b1f, (FettObject * obj));

#define g_mapScriptLine RE_ARRAY(0x0066C338, char)
#define g_navScriptLine RE_ARRAY(0x0066AFA8, char)
#define MAPNODE_LIST ((LecNode *)RE_ADDR(0x0066C530))
#define MAPNODE_FIRST RE_GLOBAL(0x0066C534, LecNode *)   // list head's successor
#define MAPNODE_END ((LecNode *)RE_ADDR(0x0066C538))
#define NAVMAP_LIST ((LecNode *)RE_ADDR(0x0066C550))
#define g_mapNodeCount RE_GLOBAL(0x0066C564, s32)
#define g_navMapCount RE_GLOBAL(0x0066C330, s32)
#define MAPNODE_FROM_NODE(n) ((FettObject *)((u8 *)(n) - 0x1e0))

// 004f5cdc
s32 __cdecl FettMapNode_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, 0x450, RE_ADDR(0x006131F8), 0xfa);
    if (r != 0)
        return r;
    FettObject *o = *out;
    FIELD(o, 0x250) = RE_GLOBAL(0x0061307C, s32);
    FIELD(o, 0x258) = RE_GLOBAL(0x00613084, s32);
    FIELD(o, 0x254) = RE_GLOBAL(0x00613080, s32);
    FIELD(o, 0x25c) = 3;
    Crt_Strcpy(FCHARS(o, 0x1e8), "Node");
    LecList_Insert((LecNode *)FCHARS(o, 0x1e0), MAPNODE_LIST, 0);
    FIELD(o, 0x260) = RE_GLOBAL(0x0066C6A4, s32);
    FIELD(o, 0x264) = RE_GLOBAL(0x0066C6A8, s32);
    if (RE_GLOBAL(0x0066C6A0, s32) == 1)
        FIELD(o, 0x24c) |= 2;
    else if (RE_GLOBAL(0x0066C6A0, s32) == 2)
        FIELD(o, 0x24c) |= 1;
    g_mapNodeCount++;
    return 0;
}
RE_HOOK(0x004F5CDC, FettMapNode_Create);

// 004f5e11
void __cdecl FettMapNode_Destroy(FettObject **obj)
{
    FettObject *o = *obj;
    if (obj == 0) {
        Insane_ErrorPrintf("%s line %d: Free Null handle.", "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c", 0x123);
    } else if (o == 0) {
        Insane_ErrorPrintf("%s line %d: Free Null object.", "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c", 0x124);
    } else {
        LecList_Remove((LecNode *)FCHARS(o, 0x1e0));
        g_mapNodeCount--;
        if (*obj != 0)
            g_fettMem->Free(*obj, "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c", 0x12a);
        *obj = 0;
    }
}
RE_HOOK(0x004F5E11, FettMapNode_Destroy);

// 004f5eab: name, name2, "%ld %lx %lx %lx", "%d %d %d", 4 skipped lines, entry count, entries.
s32 __cdecl FettMapNode_ReadScript(void *file, FettObject *obj)
{
    g_fettFile->Gets(file, g_mapScriptLine, 0xc7);
    FettDb_ReadRecordRef(FCHARS(obj, 0x1e8), g_mapScriptLine);
    g_fettFile->Gets(file, g_mapScriptLine, 0x4f);
    FettDb_ReadRecordRef(FCHARS(obj, 0x21a), g_mapScriptLine);
    g_fettFile->Gets(file, g_mapScriptLine, 0xc7);
    Crt_Sscanf(g_mapScriptLine, "%ld %lx %lx %lx", FPTR(obj, 0x24c), FPTR(obj, 0x250), FPTR(obj, 0x254),
               FPTR(obj, 0x258));
    g_fettFile->Gets(file, g_mapScriptLine, 0x4f);
    Crt_Sscanf(g_mapScriptLine, "%d %d %d", FPTR(obj, 0x25c), FPTR(obj, 0x260), FPTR(obj, 0x264));
    g_fettFile->Gets(file, g_mapScriptLine, 0x4f);
    g_fettFile->Gets(file, g_mapScriptLine, 0x4f);
    g_fettFile->Gets(file, g_mapScriptLine, 0x4f);
    g_fettFile->Gets(file, g_mapScriptLine, 0x4f);
    Crt_Sscanf(g_mapScriptLine, "%d", FPTR(obj, 0x278));
    for (s32 i = 0; i < FIELD(obj, 0x278); i++) {
        g_fettFile->Gets(file, g_mapScriptLine, 0x4f);
        FettDb_ReadRecordRef(FCHARS(obj, 0x27c + i * 0x32), g_mapScriptLine);
    }
    return 0;
}
RE_HOOK(0x004F5EAB, FettMapNode_ReadScript);

// 004f6080
s32 __cdecl FettMapNode_WriteScript(void *file, FettObject *obj, s32 indent)
{
    char pad[80];
    FettClassIndent(pad, indent, STR(RE_ADDR(0x00613300)));
    g_fettFile->Printf(file, "%s   %s\n", pad, FCHARS(obj, 0x1e8));
    g_fettFile->Printf(file, "%s   %s\n", pad, FCHARS(obj, 0x21a));
    g_fettFile->Printf(file, "%s   %ld %lx %lx %lx\n", pad, FIELD(obj, 0x24c), FIELD(obj, 0x250), FIELD(obj, 0x254),
                       FIELD(obj, 0x258));
    g_fettFile->Printf(file, "%s   %d %d %d\n", pad, FIELD(obj, 0x25c), FIELD(obj, 0x260), FIELD(obj, 0x264));
    g_fettFile->Printf(file, "%s   0\n", pad);
    g_fettFile->Printf(file, "%s    \n", pad);
    g_fettFile->Printf(file, "%s    \n", pad);
    g_fettFile->Printf(file, "%s   %d\n", pad, FIELD(obj, 0x278));
    for (s32 i = 0; i < FIELD(obj, 0x278); i++)
        g_fettFile->Printf(file, "%s   %s\n", pad, FCHARS(obj, 0x27c + i * 0x32));
    return 0;
}
RE_HOOK(0x004F6080, FettMapNode_WriteScript);

// 004f76ca: centres the map on the first mapnode and marks every mapnode (flag 1, +0x44c cleared).
s32 __cdecl FettNavMap_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, 0x378, RE_ADDR(0x006134F8), 0x400);
    if (r != 0)
        return r;
    FettObject *o = *out;
    LecList_Insert((LecNode *)FCHARS(o, 0x1e0), NAVMAP_LIST, 0);
    g_navMapCount++;
    FIELD(o, 0x324) = (s32)0xffa0a0a0;
    FIELD(o, 0x328) = (s32)0xffffffff;
    FIELD(o, 0x334) = (s32)0xff0000b4;
    FIELD(o, 0x32c) = (s32)0xff803c3c;
    FIELD(o, 0x330) = (s32)0xffff7878;
    FIELD(o, 0x360) = FettObject_Fn4f1e90();
    if (g_mapNodeCount != 0) {
        FettObject *first = MAPNODE_FROM_NODE(MAPNODE_FIRST);
        FIELD(o, 0x350) = first->rect.x + first->rect.w / 2;
        FIELD(o, 0x354) = first->rect.y + first->rect.h / 2;
        Crt_Strcpy(FCHARS(o, 0x2f0), FCHARS(first, 0x1e8));
        for (LecNode *n = MAPNODE_FIRST; n != MAPNODE_END; n = n->succ) {
            FettObject *m = MAPNODE_FROM_NODE(n);
            m->flags |= 1;
            FIELD(m, 0x44c) = 0;
        }
    }
    return 0;
}
RE_HOOK(0x004F76CA, FettNavMap_Create);

// 004f7875: the last navmap takes all mapnodes with it.
void __cdecl FettNavMap_Destroy(FettObject **obj)
{
    FettObject *o = *obj;
    if (obj == 0) {
        Insane_ErrorPrintf("%s line %d: Free Null handle.", "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c", 0x437);
    } else if (o == 0) {
        Insane_ErrorPrintf("%s line %d: Free Null object.", "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c", 0x438);
    } else {
        if (FIELD(o, 0x360) != 0)
            FettObject_Fn4f1ea7(FIELD(o, 0x360));
        LecList_Remove((LecNode *)FCHARS(o, 0x1e0));
        g_navMapCount--;
        if (g_navMapCount == 0) {
            for (LecNode *n = MAPNODE_FIRST; n != MAPNODE_END; n = MAPNODE_FIRST)
                FettObject_Destroy(MAPNODE_FROM_NODE(n));
        }
        if (*obj != 0)
            g_fettMem->Free(*obj, "D:\\Scoundrel\\Code\\Fett\\source\\O_map.c", 0x44e);
        *obj = 0;
    }
}
RE_HOOK(0x004F7875, FettNavMap_Destroy);

// 004f797e: "%d %d %d" centre, colours, "%d %d %d %d" (a zero pair at +0x344/+0x348 becomes 255), three
// record references (+0x1e8, +0x2b0, +0x2f0), then the radio refresh helper.
s32 __cdecl FettNavMap_ReadScript(void *file, FettObject *obj)
{
    g_fettFile->Gets(file, g_navScriptLine, 0x4f);
    Crt_Sscanf(g_navScriptLine, "%d %d %d", FPTR(obj, 0x350), FPTR(obj, 0x354), FPTR(obj, 0x358));
    g_fettFile->Gets(file, g_navScriptLine, 0x4f);
    Crt_Sscanf(g_navScriptLine, "%ld %lx %lx %lx %lx %lx", FPTR(obj, 0x34c), FPTR(obj, 0x324), FPTR(obj, 0x328),
               FPTR(obj, 0x32c), FPTR(obj, 0x330), FPTR(obj, 0x334));
    g_fettFile->Gets(file, g_navScriptLine, 0x4f);
    Crt_Sscanf(g_navScriptLine, "%d %d %d %d", FPTR(obj, 0x33c), FPTR(obj, 0x340), FPTR(obj, 0x344),
               FPTR(obj, 0x348));
    if (FIELD(obj, 0x344) == 0 && FIELD(obj, 0x348) == 0) {
        FIELD(obj, 0x348) = 0xff;
        FIELD(obj, 0x344) = 0xff;
    }
    g_fettFile->Gets(file, g_navScriptLine, 0x4f);
    FettDb_ReadRecordRef(FCHARS(obj, 0x1e8), FettSkipTokens(g_navScriptLine, 0));
    g_fettFile->Gets(file, g_navScriptLine, 0x4f);
    FettDb_ReadRecordRef(FCHARS(obj, 0x2b0), FettSkipTokens(g_navScriptLine, 0));
    g_fettFile->Gets(file, g_navScriptLine, 0x4f);
    FettDb_ReadRecordRef(FCHARS(obj, 0x2f0), FettSkipTokens(g_navScriptLine, 0));
    FettRadio_Fn4f9b1f(obj);
    return 0;
}
RE_HOOK(0x004F797E, FettNavMap_ReadScript);

// 004f7b6f
s32 __cdecl FettNavMap_WriteScript(void *file, FettObject *obj, s32 indent)
{
    char pad[80];
    FettClassIndent(pad, indent, STR(RE_ADDR(0x00613608)));
    g_fettFile->Printf(file, "%s   %d %d %d\n", pad, FIELD(obj, 0x350), FIELD(obj, 0x354), FIELD(obj, 0x358));
    g_fettFile->Printf(file, "%s   %ld %lx %lx %lx %lx %lx\n", pad, FIELD(obj, 0x34c), FIELD(obj, 0x324),
                       FIELD(obj, 0x328), FIELD(obj, 0x32c), FIELD(obj, 0x330), FIELD(obj, 0x334));
    g_fettFile->Printf(file, "%s   %d %d %d %d\n", pad, FIELD(obj, 0x33c), FIELD(obj, 0x340), FIELD(obj, 0x344),
                       FIELD(obj, 0x348));
    g_fettFile->Printf(file, "%s   %s\n", pad, FCHARS(obj, 0x1e8));
    g_fettFile->Printf(file, "%s   %s\n", pad, FCHARS(obj, 0x2b0));
    g_fettFile->Printf(file, "%s   %s\n", pad, FCHARS(obj, 0x2f0));
    return 0;
}
RE_HOOK(0x004F7B6F, FettNavMap_WriteScript);

RE_FUNC(0x0059EFB0, s32, __cdecl, Crt_Stricmp_m, (const char *a, const char *b));

#define MAPNODE_MAX_LINKS 8

// 004f6251: MAPNODE refresh. Forces the node to a 20x20 square around its centre, then (re)resolves its
// link names: for every entry i (names +0x27c + i*0x32, centre x +0x40c[i], centre y +0x42c[i]) it finds the
// mapnode with that name, stores that node's centre and makes sure the other node links back (the
// reverse entry gets this node's centre). An entry whose node does not exist is deleted.
// QUIRK kept: the delete shifts the entries of the LAST node the list scan looked at (`other`), not of `obj`,
// using the count of `obj`. The original leaves `other` uninitialised when the list is empty (cannot happen:
// obj itself is in the list).
void __cdecl FettMapNode_Refresh(FettObject *obj, s32 force)
{
    FIELD(obj, 0x44c) = 0;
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
    FettObject *other = 0;
#else
    FettObject *other;   // unset when the list is empty, which cannot happen: obj is in it
#endif
    for (s32 i = 0; i < FIELD(obj, 0x278); i++) {
        FIELD(obj, 0x40c + i * 4) = -1;
        FIELD(obj, 0x42c + i * 4) = -1;
        LecNode *node;
        for (node = MAPNODE_FIRST; node != MAPNODE_END; node = node->succ) {
            other = MAPNODE_FROM_NODE(node);
            if (other == obj || Crt_Stricmp_m(FCHARS(other, 0x1e8), FCHARS(obj, 0x27c + i * 0x32)) != 0)
                continue;
            FIELD(other, 0x44c) = 0;
            FIELD(obj, 0x40c + i * 4) = FIELD(other, 0x34) + FIELD(other, 0x3c) / 2;
            FIELD(obj, 0x42c + i * 4) = FIELD(other, 0x38) + FIELD(other, 0x40) / 2;
            s32 j;
            for (j = 0; j < FIELD(other, 0x278); j++) {
                if (Crt_Stricmp_m(FCHARS(obj, 0x1e8), FCHARS(other, 0x27c + j * 0x32)) == 0) {
                    FIELD(other, 0x40c + j * 4) = FIELD(obj, 0x34) + FIELD(obj, 0x3c) / 2;
                    FIELD(other, 0x42c + j * 4) = FIELD(obj, 0x38) + FIELD(obj, 0x40) / 2;
                    break;
                }
            }
            if (j >= FIELD(other, 0x278) && FIELD(other, 0x278) < MAPNODE_MAX_LINKS) {
                s32 n = FIELD(other, 0x278);
                Crt_Strcpy(FCHARS(other, 0x27c + n * 0x32), FCHARS(obj, 0x1e8));
                FIELD(other, 0x40c + n * 4) = FIELD(obj, 0x34) + FIELD(obj, 0x3c) / 2;
                FIELD(other, 0x42c + n * 4) = FIELD(obj, 0x38) + FIELD(obj, 0x40) / 2;
                FIELD(other, 0x278) = n + 1;
            }
            break;
        }
        if (node == MAPNODE_END) {
            // no node of that name: drop the entry
            FIELD(obj, 0x278)--;
#ifdef RE_FIXES
            if (other != 0)
#endif
            for (s32 j = i; j < FIELD(obj, 0x278); j++) {
                Crt_Strcpy(FCHARS(other, 0x27c + j * 0x32), FCHARS(other, 0x27c + (j + 1) * 0x32));
                FIELD(other, 0x40c + j * 4) = FIELD(other, 0x410 + j * 4);
                FIELD(other, 0x42c + j * 4) = FIELD(other, 0x430 + j * 4);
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

// 004f7cfc: NAVMAP refresh. Marks the mapnodes relative to the map's centre node (+0x2f0): +0x24c bit 0x100 =
// the centre node itself (its centre goes to +0x350 / +0x354), 0x400 = a node linked to it, 0x200 = a node that
// lies inside the map's view rectangle (the map size halved, around the centre). Registers the names of the
// centre node and of the linked nodes as local "~CODE" links on the map's link handle (+0x360).
void __cdecl FettNavMap_Refresh(FettObject *obj, s32 force)
{
    if (FIELD(obj, 0x360) != 0)
        FettObject_Fn4f1ea7(FIELD(obj, 0x360));

    LecNode *node;
    FettObject *other = 0;
    for (node = MAPNODE_FIRST; node != MAPNODE_END; node = node->succ) {
        other = MAPNODE_FROM_NODE(node);
        FIELD(other, 0x24c) &= ~0x700;
    }
    for (node = MAPNODE_FIRST; node != MAPNODE_END; node = node->succ) {
        other = MAPNODE_FROM_NODE(node);
        if (FCHARS(obj, 0x2f0)[0] == 0)
            continue;
        if (Crt_Stricmp_m(FCHARS(obj, 0x2f0), FCHARS(other, 0x1e8)) == 0) {
            FIELD(other, 0x24c) |= 0x100;
            FIELD(obj, 0x350) = FIELD(other, 0x34) + FIELD(other, 0x3c) / 2;
            FIELD(obj, 0x354) = FIELD(other, 0x38) + FIELD(other, 0x40) / 2;
        }
        for (s32 i = 0; i < FIELD(other, 0x278); i++) {
            if (Crt_Stricmp_m(FCHARS(obj, 0x2f0), FCHARS(other, 0x27c + i * 0x32)) != 0)
                continue;
            const char *tag = STR(RE_ADDR(0x00613674));   // "~CODE"
            FIELD(other, 0x24c) |= 0x400;
            if (FCHARS(other, 0x21a)[0] != 0)
                FettLink_AddLocal(FCHARS(other, 0x21a), Crt_Strlen_m(FCHARS(other, 0x21a)), tag, Crt_Strlen_m(tag),
                                  FIELD(obj, 0x324), FIELD(obj, 0x328), FIELD(obj, 0x360), other);
            FettLink_AddLocal(FCHARS(other, 0x1e8), Crt_Strlen_m(FCHARS(other, 0x1e8)), tag, Crt_Strlen_m(tag),
                              FIELD(obj, 0x324), FIELD(obj, 0x328), FIELD(obj, 0x360), other);
        }
    }

    InsaneRect view;
    view.w = (obj->rect.w << 8) / 0x200;
    view.h = (obj->rect.h << 8) / 0x200;
    view.x = FIELD(obj, 0x350) - view.w / 2;
    view.y = FIELD(obj, 0x354) - view.h / 2;
    for (node = MAPNODE_FIRST; node != MAPNODE_END; node = node->succ) {
        other = MAPNODE_FROM_NODE(node);
        if (Rect_Contains_m(&view, FIELD(other, 0x34) + FIELD(other, 0x3c) / 2, FIELD(other, 0x38) + FIELD(other, 0x40) / 2) != 0)
            FIELD(other, 0x24c) |= 0x200;
    }
    FIELD(obj, 0x364) = 0;
}
RE_HOOK(0x004F7CFC, FettNavMap_Refresh);

RE_FUNC(0x0050306E, void, __cdecl, FettDirty_AddXYWH_m, (s32 x, s32 y, s32 w, s32 h));
RE_FUNC(0x004F220A, s32, __cdecl, FettObject_Fn4f220a, (s32 *out));   // returns [0x669a18]; fills *out from [0x669a1c]

// 004f803d: NAVMAP layout, same shape as the SCROLL one (cache +0x364 valid, +0x368 / +0x36c offset, +0x370 level,
// +0x374 style) plus the value of 0x669a18 == 0 ("is frontmost") cached in +0x35c; a change dirties old and new rects.
void __cdecl FettNavMap_Layout(FettObject *obj, s32 scale, s32 force)
{
    s32 style = ((obj->flags & 4) != 0 ? 1 : 0) | ((obj->flags & 0x1000) != 0 ? 2 : 0);
    u8 level = (u8)(FIELD(obj, 0x344) + ((scale * (FIELD(obj, 0x348) - FIELD(obj, 0x344))) >> 16));
    s32 same = FIELD(obj, 0x360) == FettObject_Fn4f220a(0);
    s32 x = FIELD(obj, 0x33c) - ((scale * FIELD(obj, 0x33c)) >> 16);
    s32 y = FIELD(obj, 0x340) - ((scale * FIELD(obj, 0x340)) >> 16);
    s32 grow = obj->unk_064 + obj->unk_068;

    if (FIELD(obj, 0x364) == 0 || x != FIELD(obj, 0x368) || y != FIELD(obj, 0x36c) || level != FIELD(obj, 0x370) ||
        ((style & 3) != (FIELD(obj, 0x374) & 3) && (obj->flags & 0xe00) == 0x600) || same != FIELD(obj, 0x35c) ||
        force != 0) {
        FettDirty_AddXYWH_m(obj->rect.x - grow + FIELD(obj, 0x368), obj->rect.y - grow + FIELD(obj, 0x36c),
                            obj->rect.w + grow + grow, obj->rect.h + grow + grow);
        FettDirty_AddXYWH_m(obj->rect.x - grow + x, obj->rect.y - grow + y, obj->rect.w + grow + grow,
                            obj->rect.h + grow + grow);
        FIELD(obj, 0x35c) = same;
        FIELD(obj, 0x364) = 1;
    }
    FIELD(obj, 0x370) = level;
    FIELD(obj, 0x374) = style;
    FIELD(obj, 0x368) = x;
    FIELD(obj, 0x36c) = y;
}
RE_HOOK(0x004F803D, FettNavMap_Layout);

RE_FUNC(0x0050309C, void, __cdecl, FettDirty_Add_m, (InsaneRect *r));
#define g_inputSvc_m RE_GLOBAL(0x0070864C, void **)   // [1](key) = key is down
#define g_guiSvc_m RE_GLOBAL(0x00708640, void **)
#define g_textSvc_m RE_GLOBAL(0x0070862C, void **)    // [2] width, [3] height of text in a font (-1 = current)
#define g_navKeysPrev RE_GLOBAL(0x0066AFA0, u32)

// 004f665c: MAPNODE layout (not while a navmap is active). In editor mode (flag 4) the keys 0x166 / 0x14d /
// 0x14b / 0x148 / 0x150 (bits 1, 2, 4, 8, 0x10 of the key mask) nudge the label offset +0x260 / +0x264 when the first key
// is held together with a direction and was not held with a direction last time. When the node is not marked up to
// date (+0x44c) or the offset changed, dirties the node marker, the lines to its linked nodes and the label.
void __cdecl FettMapNode_Layout(FettObject *obj, s32 scale, s32 force)
{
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
                FIELD(obj, 0x260)++;
            if ((keys & 4) != 0)
                FIELD(obj, 0x260)--;
            if ((keys & 8) != 0)
                FIELD(obj, 0x264)--;
            if ((keys & 0x10) != 0)
                FIELD(obj, 0x264)++;
            force = 1;
        }
        g_navKeysPrev = keys;
    }
    if (FIELD(obj, 0x44c) != 0 && force == 0)
        return;

    s32 cx = obj->rect.x + obj->rect.w / 2, cy = obj->rect.y + obj->rect.h / 2;
    InsaneRect r;
    r.x = cx - FIELD(obj, 0x25c) - 1;
    r.y = cy - FIELD(obj, 0x25c) - 1;
    r.w = FIELD(obj, 0x25c) + FIELD(obj, 0x25c) + 2;
    r.h = FIELD(obj, 0x25c) + FIELD(obj, 0x25c) + 2;
    FettDirty_Add_m(&r);
    for (s32 i = 0; i < FIELD(obj, 0x278); i++) {
        s32 lx = FIELD(obj, 0x40c + i * 4), ly = FIELD(obj, 0x42c + i * 4);
        if (lx < 0 || ly < 0)
            continue;
        r.x = cx < lx ? cx : lx;
        r.y = cy < ly ? cy : ly;
        r.w = (cx - lx < 0 ? -(cx - lx) : cx - lx) + 1;
        r.h = (cy - ly < 0 ? -(cy - ly) : cy - ly) + 1;
        FettDirty_Add_m(&r);
    }
    r.x = cx + FIELD(obj, 0x260);
    r.y = cy + FIELD(obj, 0x264);
    r.w = ((s32(__cdecl *)(s32, const char *))g_textSvc_m[2])(-1, FCHARS(obj, 0x1e8)) + 2;
    r.h = ((s32(__cdecl *)(s32, const char *))g_textSvc_m[3])(-1, FCHARS(obj, 0x1e8)) + 2;
    if ((FIELD(obj, 0x24c) & 1) != 0)
        r.x -= r.w;
    else if ((FIELD(obj, 0x24c) & 2) != 0)
        r.x -= r.w / 2;
    FettDirty_Add_m(&r);
    FIELD(obj, 0x44c) = 1;
}
RE_HOOK(0x004F665C, FettMapNode_Layout);

RE_FUNC(0x005309E0, void, __cdecl, Bitmap_DrawLine_m, (InsaneBitmap *bm, InsaneRect *clip, s32 x0, s32 y0, s32 x1, s32 y1, u32 color));
// 005323b0 is really a filled ellipse with 7 arguments (bitdraw.c names it Bitmap_FrameRectBevel, 8 parameters).
RE_FUNC(0x005323B0, void, __cdecl, Bitmap_FillEllipse_m, (InsaneBitmap *bm, InsaneRect *clip, s32 x0, s32 y0, s32 x1, s32 y1, u32 color));

// 004f6b3b: MAPNODE draw (not while a navmap is active): the lines to the linked nodes (colour +0x258), the node
// disc (radius +0x25c, colour +0x254) and the name +0x1e8 at the label offset (+0x260 / +0x264, colour +0x250).
// Alignment of the name: flag 2 = 1 (centred), else flag 1 = 2, else 0.
s32 __cdecl FettMapNode_Draw(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b)
{
    if (g_navMapCount != 0)
        return 0;
    s32 cx = obj->rect.x + obj->rect.w / 2, cy = obj->rect.y + obj->rect.h / 2;
    for (s32 i = 0; i < FIELD(obj, 0x278); i++) {
        if (FIELD(obj, 0x40c + i * 4) >= 0 && FIELD(obj, 0x42c + i * 4) >= 0)
            Bitmap_DrawLine_m(dst, clip, cx, cy, FIELD(obj, 0x40c + i * 4), FIELD(obj, 0x42c + i * 4), FIELD(obj, 0x258));
    }
    s32 radius = FIELD(obj, 0x25c);
    Bitmap_FillEllipse_m(dst, clip, cx - radius, cy - radius, cx + radius, cy + radius, FIELD(obj, 0x254));
    s32 align = (FIELD(obj, 0x24c) & 2) != 0 ? 1 : ((FIELD(obj, 0x24c) & 1) != 0 ? 2 : 0);
    ((FettDrawTextFn)g_textSvc_m[6])(-1, dst, clip, cx + FIELD(obj, 0x260), cy + FIELD(obj, 0x264), FIELD(obj, 0x250), 0, align,
                                     0, FCHARS(obj, 0x1e8));
    return 0;
}
RE_HOOK(0x004F6B3B, FettMapNode_Draw);

typedef s32(__cdecl *NavTextDrawFn)(s32 font, InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, u32 color, s32 bg, s32 flags,
                                    InsaneRect *box, const char *text);
typedef void(__cdecl *NavTextPrintfFn)(s32 font, InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, u32 color, s32 bg, s32 flags,
                                       InsaneRect *box, const char *fmt, ...);

// 004f82b7: NAVMAP draw. Shade and frame, then (in the editor, with flag 4 and the cursor keys pressed) scrolls the view
// (+0x350 / +0x354), draws the links between the visible nodes (flag 0x200 of a node) as lines (colour +0x334), the nodes
// as filled circles (+0x32c, selected +0x330), clamps the labels of nodes that are outside the view to the border with
// an arrow character (node flag 0x400, glyphs 0x1b..0x1e / 0x20) and finally prints the labels, sorted by height and pushed
// apart by 10 pixels so they do not overlap. Everything is placed with a scale of 2 (view units -> pixels).
// As in the original, the clip rectangle is only computed when `clip` is given (without a clip it stays uninitialised).
s32 __cdecl FettNavMap_Draw(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b)
{
    InsaneRect R;
    const char *selected = 0;
    if (clip != 0) {
        s32 grow = FIELD(obj, 0x68) + FIELD(obj, 0x64);
        R.x = obj->rect.x - grow + FIELD(obj, 0x368);
        R.y = obj->rect.y - grow + FIELD(obj, 0x36c);
        R.w = obj->rect.w + grow * 2;
        R.h = obj->rect.h + grow * 2;
        if (Fett_RectIntersect(&R, &R, clip) != 0)
            return 0;
    }
    Fett_DrawShade(obj, dst, &R, obj->rect.x + FIELD(obj, 0x368), obj->rect.y + FIELD(obj, 0x36c), obj->rect.w, obj->rect.h,
                   ((u32)FIELD(obj, 0x370) * (u8)((u32)FIELD(obj, 0x74) >> 24)) >> 8);
    Fett_DrawEditorFrame(obj, dst, &R, obj->rect.x + FIELD(obj, 0x368), obj->rect.y + FIELD(obj, 0x36c), obj->rect.w,
                         obj->rect.h, ((u32)FIELD(obj, 0x370) * (u8)((u32)FIELD(obj, 0x6c) >> 24)) >> 8);
    clip = &R;
    if (b != 0 && (FIELD(obj, 0x98) & 4) != 0) {
        if (((s32(__cdecl *)(s32))g_inputSvc_m[1])(0x14d) != 0)
            FIELD(obj, 0x350)++;
        if (((s32(__cdecl *)(s32))g_inputSvc_m[1])(0x14b) != 0)
            FIELD(obj, 0x350)--;
        if (((s32(__cdecl *)(s32))g_inputSvc_m[1])(0x148) != 0)
            FIELD(obj, 0x354)--;
        if (((s32(__cdecl *)(s32))g_inputSvc_m[1])(0x150) != 0)
            FIELD(obj, 0x354)++;
        FIELD(obj, 0x364) = 0;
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
    T.x += FIELD(obj, 0x368);
    T.y += FIELD(obj, 0x36c);
    L.x += FIELD(obj, 0x368);
    L.y += FIELD(obj, 0x36c);

    // screen position (in the object) of a view coordinate
#define NAV_X(v) (((v) - FIELD(obj, 0x350)) * 2 + obj->rect.x + obj->rect.w / 2 + FIELD(obj, 0x368))
#define NAV_Y(v) (((v) - FIELD(obj, 0x354)) * 2 + obj->rect.y + obj->rect.h / 2 + FIELD(obj, 0x36c))
    LecNode *node;
    FettObject *other;
    for (node = MAPNODE_FIRST; node != MAPNODE_END; node = node->succ) {
        other = MAPNODE_FROM_NODE(node);
        if ((FIELD(other, 0x24c) & 0x200) == 0)
            continue;
        s32 cx = NAV_X(FIELD(other, 0x34) + FIELD(other, 0x3c) / 2);
        s32 cy = NAV_Y(FIELD(other, 0x38) + FIELD(other, 0x40) / 2);
        for (s32 i = 0; i < FIELD(other, 0x278); i++) {
            if (FIELD(other, 0x40c + i * 4) < 0 || FIELD(other, 0x42c + i * 4) < 0)
                continue;
            Bitmap_DrawLine_m(dst, clip, cx, cy, NAV_X(FIELD(other, 0x40c + i * 4)), NAV_Y(FIELD(other, 0x42c + i * 4)),
                              FIELD(obj, 0x334));
        }
    }
    for (node = MAPNODE_FIRST; node != MAPNODE_END; node = node->succ) {
        other = MAPNODE_FROM_NODE(node);
        if ((FIELD(other, 0x24c) & 0x200) == 0)
            continue;
        s32 cx = NAV_X(FIELD(other, 0x34) + FIELD(other, 0x3c) / 2);
        s32 cy = NAV_Y(FIELD(other, 0x38) + FIELD(other, 0x40) / 2);
        s32 r = FIELD(other, 0x25c);
        Bitmap_FillEllipse_m(dst, clip, cx - r, cy - r, cx + r, cy + r,
                             (FIELD(other, 0x24c) & 0x100) != 0 ? FIELD(obj, 0x330) : FIELD(obj, 0x32c));
    }

    // collect the labels
    s32 n = 0;
    s32 lblX[50], lblY[50], P[50];
    const char *lblText[50];
    for (node = MAPNODE_FIRST; node != MAPNODE_END; node = node->succ) {
        other = MAPNODE_FROM_NODE(node);
        if ((FIELD(other, 0x24c) & 0x200) != 0 && n < 0x32) {
            lblX[n] = NAV_X(FIELD(other, 0x34) + FIELD(other, 0x3c) / 2);
            lblY[n] = NAV_Y(FIELD(other, 0x38) + FIELD(other, 0x40) / 2) - 0xf;
            lblText[n] = FCHARS(other, 0x1e8);
            if ((FIELD(other, 0x24c) & 0x100) != 0)
                selected = lblText[n];
            n++;
        } else if ((FIELD(other, 0x24c) & 0x400) != 0) {
            // node outside the view: pinned to the border, drawn as an arrow glyph pointing at it
            s32 glyph = 0x20;
            s32 px = NAV_X(FIELD(other, 0x34) + FIELD(other, 0x3c) / 2);
            s32 py = NAV_Y(FIELD(other, 0x38) + FIELD(other, 0x40) / 2);
            s32 cx0 = obj->rect.x + obj->rect.w / 2 + FIELD(obj, 0x368);
            s32 cy0 = obj->rect.y + obj->rect.h / 2 + FIELD(obj, 0x36c);
            if (px < obj->rect.x + FIELD(obj, 0x368)) {
                py = cy0 + (py - cy0) * (obj->rect.x - cx0 + FIELD(obj, 0x368)) / (px - cx0);
                px = obj->rect.x + FIELD(obj, 0x368);
                glyph = 0x1d;
            } else if (px > obj->rect.x + obj->rect.w + FIELD(obj, 0x368)) {
                py = cy0 + (py - cy0) * (obj->rect.x + obj->rect.w - cx0 + FIELD(obj, 0x368)) / (px - cx0);
                px = obj->rect.x + obj->rect.w + FIELD(obj, 0x368);
                glyph = 0x1e;
            }
            if (py < obj->rect.y + FIELD(obj, 0x36c)) {
                px = cx0 + (px - cx0) * (obj->rect.y - cy0 + FIELD(obj, 0x36c)) / (py - cy0);
                py = obj->rect.y + FIELD(obj, 0x36c);
                glyph = 0x1b;
            } else if (py > obj->rect.y + obj->rect.h + FIELD(obj, 0x36c)) {
                px = cx0 + (px - cx0) * (obj->rect.y + obj->rect.h - cy0 + FIELD(obj, 0x36c)) / (py - cy0);
                py = obj->rect.y + obj->rect.h + FIELD(obj, 0x36c);
                glyph = 0x1c;
            }
            s32 font = ((s32(__cdecl *)(void))g_guiSvc_m[0xc / 4])();
            ((NavTextPrintfFn)g_textSvc_m[0x1c / 4])(font, dst, clip, px, py, FIELD(obj, 0x324), 0, 4, &L, "%c", glyph);
            if (n < 0x32) {
                lblX[n] = px;
                lblY[n] = py + 3;
                lblText[n] = FCHARS(other, 0x21a)[0] != 0 ? FCHARS(other, 0x21a) : FCHARS(other, 0x1e8);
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
        u32 color = lblText[i] == selected ? FIELD(obj, 0x328) : FIELD(obj, 0x324);
        ((NavTextDrawFn)g_fettTextSvc[6])(-1, dst, clip, lblX[i], P[i], color, 0, 5, &T, lblText[i]);
    }
#undef NAV_X
#undef NAV_Y
    return 0;
}
RE_HOOK(0x004F82B7, FettNavMap_Draw);
