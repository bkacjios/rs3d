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
#define MAP_LIST_END ((LecNode *)RE_ADDR(0x0066C538))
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
    if (((s32(__cdecl *)(s32, const char *, s32, char *, char *))g_guiSvc_m[0x84 / 4])(0, STR(RE_ADDR(0x00613374)), 0x31, name,
                                                                                         FCHARS(obj, 0x1e8)) != 0)
        return;
    LecNode *n;
    for (n = MAP_LIST_FIRST; n != MAP_LIST_END; n = n->succ) {
        if (Crt_Stricmp_m2(name, FCHARS(NODE_OBJ(n), 0x1e8)) == 0) {
            MSGBOX(RE_ADDR(0x006133AC), RE_ADDR(0x006133A0), RE_ADDR(0x00613388));   // "'%s' alread exists"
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
        ((void(__cdecl *)(s32, const char *, s32, char *, char *))g_guiSvc_m[0x84 / 4])(0, STR(RE_ADDR(0x006133B8)), 0x31,
                                                                                         FCHARS(obj, 0x21a),
                                                                                         FCHARS(obj, 0x21a));
        break;
    case 2: {
        if (FIELD(obj, 0x278) >= 8)
            break;
        char *target = FettMapNode_PickNode(STR(RE_ADDR(0x006133CC)));
        if (target == 0)
            break;
        if (Crt_Stricmp_m2(FCHARS(obj, 0x1e8), target) == 0) {
            MSGBOX(RE_ADDR(0x00613404), RE_ADDR(0x006133F8), RE_ADDR(0x006133E0));   // "Cannot link to self"
            break;
        }
        s32 i;
        for (i = 0; i < FIELD(obj, 0x278); i++) {
            if (Crt_Stricmp_m2(LINK(obj, i), target) == 0) {
                MSGBOX(RE_ADDR(0x00613434), RE_ADDR(0x00613428), RE_ADDR(0x00613410));   // "Link already exists"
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
            MSGBOX(RE_ADDR(0x00613464), RE_ADDR(0x00613458), RE_ADDR(0x00613440));   // "No links to delete"
            break;
        }
        s32 sel = FettMapNode_ChooseNode_m(STR(RE_ADDR(0x00613470)), obj);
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
    RE_GLOBAL(0x006116FC, u32) = RE_CODE(0x004F7190);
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
    RE_GLOBAL(0x0061106C, s32) = RE_ADDR(0x0066C6A0);
    RE_GLOBAL(0x006110C8, s32) = RE_ADDR(0x0066C6A4);
    RE_GLOBAL(0x00611124, s32) = RE_ADDR(0x0066C6A8);
    if (((s32(__cdecl *)(s32, void *))g_guiSvc_m[0x98 / 4])(0, (void *)RE_ADDR(0x006116E0)) == 0) {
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

RE_FUNC(0x004F7CFC, void, __cdecl, FettNavMap_Refresh_m, (FettObject *obj, s32 force));
#define NM_PATCH(addr, var) (RE_AT(addr, s32 *) = &(var))
#define NM_RGB(c, i) (((u32)(c) >> (8 * (i))) & 0xff)
#define NM_PACK(r, g, b) (((r) & 0xff) | (((g) & 0xff) << 8) | (((b) & 0xff) << 16) | (s32)0xff000000)

// 004f9458: NAVMAP properties (static template 0x612688, mode callback FettRadio_EditMode 0x4f9910). Edits the
// opaque colours +0x324 +0x328 +0x32c +0x330 +0x334 (r g b each), the shade mode (+0x98 bits 9..11), +0x64 / +0x68
// and the colours +0x6c / +0x74 with alpha. Refreshes the map afterwards when accepted.
void __cdecl FettNavMap_EditProperties(FettObject *obj)
{
    RE_GLOBAL(0x006126A4, u32) = RE_CODE(0x004F9910);
    RE_GLOBAL(0x0066C560, FettObject *) = obj;
    s32 c324[3], c328[3], c334[3], c32c[3], c330[3];
    s32 c6c[4], c74[4];
    for (s32 i = 0; i < 3; i++) {
        c324[i] = NM_RGB(FIELD(obj, 0x324), i);
        c328[i] = NM_RGB(FIELD(obj, 0x328), i);
        c334[i] = NM_RGB(FIELD(obj, 0x334), i);
        c32c[i] = NM_RGB(FIELD(obj, 0x32c), i);
        c330[i] = NM_RGB(FIELD(obj, 0x330), i);
    }
    for (s32 i = 0; i < 4; i++) {
        c6c[i] = NM_RGB(FIELD(obj, 0x6c), i);
        c74[i] = NM_RGB(FIELD(obj, 0x74), i);
    }
    s32 shade = (FIELD(obj, 0x98) & 0xe00) >> 9;
    s32 v64 = FIELD(obj, 0x64), v68 = FIELD(obj, 0x68);
    NM_PATCH(RE_ADDR(0x006118E0), c324[0]);
    NM_PATCH(RE_ADDR(0x0061193C), c324[1]);
    NM_PATCH(RE_ADDR(0x00611998), c324[2]);
    NM_PATCH(RE_ADDR(0x00611AAC), c328[0]);
    NM_PATCH(RE_ADDR(0x00611B08), c328[1]);
    NM_PATCH(RE_ADDR(0x00611B64), c328[2]);
    NM_PATCH(RE_ADDR(0x00612010), c334[0]);
    NM_PATCH(RE_ADDR(0x0061206C), c334[1]);
    NM_PATCH(RE_ADDR(0x006120C8), c334[2]);
    NM_PATCH(RE_ADDR(0x00611C78), c32c[0]);
    NM_PATCH(RE_ADDR(0x00611CD4), c32c[1]);
    NM_PATCH(RE_ADDR(0x00611D30), c32c[2]);
    NM_PATCH(RE_ADDR(0x00611E44), c330[0]);
    NM_PATCH(RE_ADDR(0x00611EA0), c330[1]);
    NM_PATCH(RE_ADDR(0x00611EFC), c330[2]);
    NM_PATCH(RE_ADDR(0x006121DC), shade);
    NM_PATCH(RE_ADDR(0x00612238), v64);
    NM_PATCH(RE_ADDR(0x00612294), v68);
    NM_PATCH(RE_ADDR(0x006122F0), c6c[0]);
    NM_PATCH(RE_ADDR(0x0061234C), c6c[1]);
    NM_PATCH(RE_ADDR(0x006123A8), c6c[2]);
    NM_PATCH(RE_ADDR(0x00612404), c6c[3]);
    NM_PATCH(RE_ADDR(0x00612518), c74[0]);
    NM_PATCH(RE_ADDR(0x00612574), c74[1]);
    NM_PATCH(RE_ADDR(0x006125D0), c74[2]);
    NM_PATCH(RE_ADDR(0x0061262C), c74[3]);
    if (((s32(__cdecl *)(s32, void *))g_guiSvc_m[0x98 / 4])(0, (void *)RE_ADDR(0x00612688)) != 0)
        return;
    FIELD(obj, 0x324) = NM_PACK(c324[0], c324[1], c324[2]);
    FIELD(obj, 0x328) = NM_PACK(c328[0], c328[1], c328[2]);
    FIELD(obj, 0x334) = NM_PACK(c334[0], c334[1], c334[2]);
    FIELD(obj, 0x32c) = NM_PACK(c32c[0], c32c[1], c32c[2]);
    FIELD(obj, 0x330) = NM_PACK(c330[0], c330[1], c330[2]);
    FIELD(obj, 0x98) &= ~0xe00;
    FIELD(obj, 0x98) |= (shade << 9) & 0xe00;
    FIELD(obj, 0x64) = v64;
    FIELD(obj, 0x68) = v68;
    FIELD(obj, 0x6c) = (c6c[0] & 0xff) | ((c6c[1] & 0xff) << 8) | ((c6c[2] & 0xff) << 16) | ((c6c[3] & 0xff) << 24);
    FIELD(obj, 0x74) = (c74[0] & 0xff) | ((c74[1] & 0xff) << 8) | ((c74[2] & 0xff) << 16) | ((c74[3] & 0xff) << 24);
    FettNavMap_Refresh_m(obj, 1);
}
RE_HOOK(0x004F9458, FettNavMap_EditProperties);
