// Fett/source/O_map_edit.c: MAPNODE class editing: rename (EditText), the node properties dialog and its button
// callback (alias, add link, delete link). Node objects sit in the list at 0x66c530 (LecNode at +0x1e0), up to 8 link
// names of 0x32 bytes at +0x27c, link count at +0x278. Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

RE_FUNC(0x004F6251, void, __cdecl, FettMapNode_Refresh_m, (FettObject *obj, s32 force));
RE_FUNC(0x004F7538, char *, __cdecl, FettMapNode_PickNode, (const char *title));
RE_FUNC(0x004F75D3, s32, __cdecl, FettMapNode_ChooseNode_m, (const char *title, FettObject *obj));
RE_FUNC(0x0059EFB0, s32, __cdecl, Crt_Stricmp_m2, (const char *a, const char *b));
#define g_guiSvc_m RE_GLOBAL(0x00708640, void **)
#define MAP_LIST_FIRST RE_GLOBAL(0x0066C534, LecNode *)
#define MAP_LIST_END ((LecNode *)0x0066C538)
#define MAP_OBJ RE_GLOBAL(0x0066C54C, FettObject *)
#define NODE_OBJ(n) ((FettObject *)((u8 *)(n) - 0x1e0))
#define LINK(o, i) FCHARS(o, 0x27c + (i) * 0x32)
#define RGB3(r, g, b) (((r) & 0xff) | (((g) & 0xff) << 8) | (((b) & 0xff) << 16) | (s32)0xff000000)

// GUI slot +0x80: message box (error title, button text, message).
#define MSGBOX(err, okay, msg) \
    (((void(__cdecl *)(s32, const char *, const char *, s32, s32, s32, s32, s32, const char *))g_guiSvc_m[0x80 / 4])( \
        0, STR(err), STR(okay), 0, 0, 0x6f, 0, 0, STR(msg)))

// 004f6d29: rename the node (GUI +0x84 text input), refusing a name another node has; links of other nodes that
// pointed to the old name follow the rename.
void __cdecl FettMapNode_EditText(FettObject *obj)
{
    char name[0x34];
    if (((s32(__cdecl *)(s32, const char *, s32, char *, char *))g_guiSvc_m[0x84 / 4])(0, STR(0x00613374), 0x31, name,
                                                                                         FCHARS(obj, 0x1e8)) != 0)
        return;
    LecNode *n;
    for (n = MAP_LIST_FIRST; n != MAP_LIST_END; n = n->succ) {
        if (Crt_Stricmp_m2(name, FCHARS(NODE_OBJ(n), 0x1e8)) == 0) {
            MSGBOX(0x006133AC, 0x006133A0, 0x00613388);   // "'%s' alread exists"
            break;
        }
    }
    if (n != MAP_LIST_END)
        return;
    for (n = MAP_LIST_FIRST; n != MAP_LIST_END; n = n->succ) {
        FettObject *other = NODE_OBJ(n);
        for (s32 j = 0; j < FIELD(other, 0x278); j++) {
            if (Crt_Stricmp_m2(LINK(other, j), FCHARS(obj, 0x1e8)) == 0)
                Crt_Strcpy(LINK(other, j), name);
        }
    }
    Crt_Strcpy(FCHARS(obj, 0x1e8), name);
}
RE_HOOK(0x004F6D29, FettMapNode_EditText);

// 004f7190: button callback of the node properties dialog: 0 rename, 1 alias text (+0x21a), 2 add a link, 3 delete a link.
s32 __cdecl FettMapNode_AliasNodeDialog_7190(s32 a, s32 b, s32 which)
{
    FettObject *obj = MAP_OBJ;
    switch (which) {
    case 0:
        FettMapNode_EditText(obj);
        break;
    case 1:
        ((void(__cdecl *)(s32, const char *, s32, char *, char *))g_guiSvc_m[0x84 / 4])(0, STR(0x006133B8), 0x31,
                                                                                         FCHARS(obj, 0x21a),
                                                                                         FCHARS(obj, 0x21a));
        break;
    case 2: {
        if (FIELD(obj, 0x278) >= 8)
            break;
        char *target = FettMapNode_PickNode(STR(0x006133CC));
        if (target == 0)
            break;
        if (Crt_Stricmp_m2(FCHARS(obj, 0x1e8), target) == 0) {
            MSGBOX(0x00613404, 0x006133F8, 0x006133E0);   // "Cannot link to self"
            break;
        }
        s32 i;
        for (i = 0; i < FIELD(obj, 0x278); i++) {
            if (Crt_Stricmp_m2(LINK(obj, i), target) == 0) {
                MSGBOX(0x00613434, 0x00613428, 0x00613410);   // "Link already exists"
                break;
            }
        }
        if (i >= FIELD(obj, 0x278)) {
            Crt_Strcpy(LINK(obj, FIELD(obj, 0x278)), target);
            FIELD(obj, 0x278)++;
        }
        break;
    }
    case 3: {
        if (FIELD(obj, 0x278) == 0) {
            MSGBOX(0x00613464, 0x00613458, 0x00613440);   // "No links to delete"
            break;
        }
        s32 sel = FettMapNode_ChooseNode_m(STR(0x00613470), obj);
        if (sel < 0)
            break;
        // Remove the reverse link of every node whose name equals the removed link's target.
        for (LecNode *n = MAP_LIST_FIRST; n != MAP_LIST_END; n = n->succ) {
            FettObject *other = NODE_OBJ(n);
            if (Crt_Stricmp_m2(LINK(obj, sel), FCHARS(other, 0x1e8)) != 0)
                continue;
            for (s32 j = 0; j < FIELD(other, 0x278); j++) {
                if (Crt_Stricmp_m2(LINK(other, j), FCHARS(obj, 0x1e8)) != 0)
                    continue;
                FIELD(other, 0x278)--;
                for (; j < FIELD(other, 0x278); j++)
                    Crt_Strcpy(LINK(other, j), LINK(other, j + 1));
            }
        }
        FIELD(obj, 0x278)--;
        for (s32 i = sel; i < FIELD(obj, 0x278); i++)
            Crt_Strcpy(LINK(obj, i), LINK(obj, i + 1));
        break;
    }
    }
    return 0;
}
RE_HOOK(0x004F7190, FettMapNode_AliasNodeDialog_7190);

// 004f6e9c: MAPNODE properties: colours +0x258 / +0x250 / +0x254 (r g b), position-mode (+0x24c bit 1 -> 2, bit 2 -> 1),
// and +0x260 / +0x264 which the dialog edits in place through globals. The new colours are also stored in the
// defaults at 0x61307c..0x613084.
void __cdecl FettMapNode_EditProperties(FettObject *obj)
{
    RE_GLOBAL(0x006116FC, u32) = 0x004F7190;
    MAP_OBJ = obj;
    s32 c8r = FIELD(obj, 0x258) & 0xff, c8g = (FIELD(obj, 0x258) >> 8) & 0xff, c8b = (FIELD(obj, 0x258) >> 16) & 0xff;
    s32 c0r = FIELD(obj, 0x250) & 0xff, c0g = (FIELD(obj, 0x250) >> 8) & 0xff, c0b = (FIELD(obj, 0x250) >> 16) & 0xff;
    s32 c4r = FIELD(obj, 0x254) & 0xff, c4g = (FIELD(obj, 0x254) >> 8) & 0xff, c4b = (FIELD(obj, 0x254) >> 16) & 0xff;
    RE_GLOBAL(0x0066C6A4, s32) = FIELD(obj, 0x260);
    RE_GLOBAL(0x0066C6A8, s32) = FIELD(obj, 0x264);
    RE_GLOBAL(0x0066C6A0, s32) = (FIELD(obj, 0x24c) & 1) ? 2 : ((FIELD(obj, 0x24c) & 2) != 0);
    RE_GLOBAL(0x006115D0, s32 *) = &c8r;
    RE_GLOBAL(0x0061162C, s32 *) = &c8g;
    RE_GLOBAL(0x00611688, s32 *) = &c8b;
    RE_GLOBAL(0x00611238, s32 *) = &c0r;
    RE_GLOBAL(0x00611294, s32 *) = &c0g;
    RE_GLOBAL(0x006112F0, s32 *) = &c0b;
    RE_GLOBAL(0x00611404, s32 *) = &c4r;
    RE_GLOBAL(0x00611460, s32 *) = &c4g;
    RE_GLOBAL(0x006114BC, s32 *) = &c4b;
    RE_GLOBAL(0x0061106C, s32) = 0x0066C6A0;
    RE_GLOBAL(0x006110C8, s32) = 0x0066C6A4;
    RE_GLOBAL(0x00611124, s32) = 0x0066C6A8;
    if (((s32(__cdecl *)(s32, void *))g_guiSvc_m[0x98 / 4])(0, (void *)0x006116E0) == 0) {
        FIELD(obj, 0x260) = RE_GLOBAL(0x0066C6A4, s32);
        FIELD(obj, 0x264) = RE_GLOBAL(0x0066C6A8, s32);
        FIELD(obj, 0x258) = RGB3(c8r, c8g, c8b);
        RE_GLOBAL(0x00613084, s32) = FIELD(obj, 0x258);
        FIELD(obj, 0x250) = RGB3(c0r, c0g, c0b);
        RE_GLOBAL(0x0061307C, s32) = FIELD(obj, 0x250);
        FIELD(obj, 0x254) = RGB3(c4r, c4g, c4b);
        RE_GLOBAL(0x00613080, s32) = FIELD(obj, 0x254);
        FIELD(obj, 0x24c) &= ~3;
        if (RE_GLOBAL(0x0066C6A0, s32) == 1)
            FIELD(obj, 0x24c) |= 2;
        else if (RE_GLOBAL(0x0066C6A0, s32) == 2)
            FIELD(obj, 0x24c) |= 1;
    }
    FettMapNode_Refresh_m(obj, 1);
}
RE_HOOK(0x004F6E9C, FettMapNode_EditProperties);
