// Fett/source/O_map_edit.c: MAPNODE class editing: rename (EditText), the node properties dialog and its button
// callback (alias, add link, delete link). The structs are in O_map.h. Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"
#include "Libs/insane/source/window/dialog.h"
#include "O_map.h"

RE_FUNC(0x004F6251, void, __cdecl, FettMapNode_Refresh_m, (FettObject *obj, s32 force));
RE_FUNC(0x004F7538, char *, __cdecl, FettMapNode_PickNode, (const char *title));
RE_FUNC(0x004F75D3, s32, __cdecl, FettMapNode_ChooseNode_m, (const char *title, FettObject *obj));
RE_FUNC(0x0059EFB0, s32, __cdecl, Crt_Stricmp_m2, (const char *a, const char *b));
#define g_guiSvc_m RE_VIEW(void* *, g_fettGui)
#define MAP_LIST_FIRST g_mapNodeList.first
#define MAP_LIST_END ((LecNode *)&g_mapNodeList.last)
RE_VAR(0x0066C54C, FettObject *, MAP_OBJ);
RE_VAR_DEF(0x0066C54C, 0x4, FettObject *, MAP_OBJ);
RE_VAR(0x0066C560, FettObject *, g_mapEditObj);
RE_VAR_DEF(0x0066C560, 0x4, FettObject *, g_mapEditObj);
#define RGB3(r, g, b) (((r) & 0xff) | (((g) & 0xff) << 8) | (((b) & 0xff) << 16) | (s32)0xff000000)

// GUI slot +0x80: message box (error title, button text, message).
#define MSGBOX(err, okay, msg) \
    (((void(__cdecl *)(void *, const char *, const char *, const char *, const char *, s32, s32, s32, const char *))g_guiSvc_m[0x80 / 4])( \
        0, STR(err), STR(okay), 0, 0, 0x6f, 0, 0, STR(msg)))

// 004f6d29: rename the node (GUI +0x84 text input), refusing a name another node has; links of other nodes that
// pointed to the old name follow the rename.
void __cdecl FettMapNode_EditText(FettObject *obj)
{
    FettMapNode *self = (FettMapNode *)obj;
    char name[0x34];
    if (((s32(__cdecl *)(void *, const char *, s32, char *, char *))g_guiSvc_m[0x84 / 4])(0, STR(RE_ADDR(0x00613374)), 0x31, name,
                                                                                         self->title) != 0)
        return;
    LecNode *n;
    for (n = MAP_LIST_FIRST; n != MAP_LIST_END; n = n->succ) {
        if (Crt_Stricmp_m2(name, MAPNODE_OF(n)->title) == 0) {
            MSGBOX(RE_ADDR(0x006133AC), RE_ADDR(0x006133A0), RE_ADDR(0x00613388));   // "'%s' alread exists"
            break;
        }
    }
    if (n != MAP_LIST_END)
        return;
    for (n = MAP_LIST_FIRST; n != MAP_LIST_END; n = n->succ) {
        FettMapNode *other = MAPNODE_OF(n);
        for (s32 j = 0; j < other->linkCount; j++) {
            if (Crt_Stricmp_m2(other->linkNames[j], self->title) == 0)
                Crt_Strcpy(other->linkNames[j], name);
        }
    }
    Crt_Strcpy(self->title, name);
}
RE_HOOK(0x004F6D29, FettMapNode_EditText);

// 004f7190: button callback of the node properties dialog: 0 rename, 1 alias, 2 add a link, 3 delete a link.
s32 __cdecl FettMapNode_AliasNodeDialog_7190(InsaneBitmap *surface, InsaneRect *rect, s32 which)
{
    FettObject *obj = MAP_OBJ;
    FettMapNode *self = (FettMapNode *)obj;
    switch (which) {
    case 0:
        FettMapNode_EditText(obj);
        break;
    case 1:
        ((void(__cdecl *)(void *, const char *, s32, char *, char *))g_guiSvc_m[0x84 / 4])(0, STR(RE_ADDR(0x006133B8)), 0x31,
                                                                                         self->alias,
                                                                                         self->alias);
        break;
    case 2: {
        if (self->linkCount >= 8)
            break;
        char *target = FettMapNode_PickNode(STR(RE_ADDR(0x006133CC)));
        if (target == 0)
            break;
        if (Crt_Stricmp_m2(self->title, target) == 0) {
            MSGBOX(RE_ADDR(0x00613404), RE_ADDR(0x006133F8), RE_ADDR(0x006133E0));   // "Cannot link to self"
            break;
        }
        s32 i;
        for (i = 0; i < self->linkCount; i++) {
            if (Crt_Stricmp_m2(self->linkNames[i], target) == 0) {
                MSGBOX(RE_ADDR(0x00613434), RE_ADDR(0x00613428), RE_ADDR(0x00613410));   // "Link already exists"
                break;
            }
        }
        if (i >= self->linkCount) {
            Crt_Strcpy(self->linkNames[self->linkCount], target);
            self->linkCount++;
        }
        break;
    }
    case 3: {
        if (self->linkCount == 0) {
            MSGBOX(RE_ADDR(0x00613464), RE_ADDR(0x00613458), RE_ADDR(0x00613440));   // "No links to delete"
            break;
        }
        s32 sel = FettMapNode_ChooseNode_m(STR(RE_ADDR(0x00613470)), obj);
        if (sel < 0)
            break;
        // Remove the reverse link of every node whose name equals the removed link's target.
        for (LecNode *n = MAP_LIST_FIRST; n != MAP_LIST_END; n = n->succ) {
            FettMapNode *other = MAPNODE_OF(n);
            if (Crt_Stricmp_m2(self->linkNames[sel], other->title) != 0)
                continue;
            for (s32 j = 0; j < other->linkCount; j++) {
                if (Crt_Stricmp_m2(other->linkNames[j], self->title) != 0)
                    continue;
                other->linkCount--;
                for (; j < other->linkCount; j++)
                    Crt_Strcpy(other->linkNames[j], other->linkNames[j + 1]);
            }
        }
        self->linkCount--;
        for (s32 i = sel; i < self->linkCount; i++)
            Crt_Strcpy(self->linkNames[i], self->linkNames[i + 1]);
        break;
    }
    }
    return 0;
}
RE_HOOK(0x004F7190, FettMapNode_AliasNodeDialog_7190);

RE_VAR(0x00610EF8, DlgItem[22], g_mapNodeDlgItems);
RE_VAR_DATA(0x00610EF8, 0x7e8, DlgItem[22], g_mapNodeDlgItems, {
    {0, {0}, 0, "^f01Rename...", 120, 102, 5, 180, 140, 25, 0, 1, .choices = (const char **)'r'},
    {0, {0}, 0, "^f01Alias...", 120, 102, 5, 210, 140, 25, 0, 1, .choices = (const char **)'r'},
    {0, {0}, 0, "^f01Add Link...", 120, 102, 5, 240, 140, 25, 0, 1, .choices = (const char **)'a'},
    {0, {0}, 0, "^f01Delete Link...", 120, 157, 5, 270, 140, 25, 0, 1, .choices = (const char **)'d'},
    {2, {0}, 0, "^f01Justify Text", 5, 7, 5, 5, 140, 77, 0, 2, .flags = 0x2,
     .choices = (const char *[]){"^f01Left", "^f01Center", "^f01Right"}, .choiceCount = 3},
    {1, {0}, 0, "^f01Text X Offset: %ld pixels  ", 5, 95, 5, 110, 140, 20, -25, 25},
    {1, {0}, 0, "^f01Text Y Offset: %ld pixels  ", 5, 130, 5, 145, 140, 20, -25, 25},
    {7, {0}, 0, "", 0, 0, 180, 10, 170, 90},
    {6, {0}, 0, "^f02Text", 185, 13, 185, 13, 0, 0},
    {1, {0}, 0, "R: %03ld", 305, 35, 185, 35, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 305, 55, 185, 55, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 305, 75, 185, 75, 110, 18, 0, 255},
    {7, {0}, 0, "", 0, 0, 180, 210, 170, 90},
    {6, {0}, 0, "^f02Node Color", 185, 213, 185, 213, 0, 0},
    {1, {0}, 0, "R: %03ld", 305, 235, 185, 235, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 305, 255, 185, 255, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 305, 275, 185, 275, 110, 18, 0, 255},
    {7, {0}, 0, "", 0, 0, 180, 110, 170, 90},
    {6, {0}, 0, "^f02Link Color", 185, 113, 185, 113, 0, 0},
    {1, {0}, 0, "R: %03ld", 305, 135, 185, 135, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 305, 155, 185, 155, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 305, 175, 185, 175, 110, 18, 0, 255},
});
RE_VAR(0x006116E0, DlgTemplate, g_mapNodeDlg);
RE_VAR_DATA(0x006116E0, 0x30, DlgTemplate, g_mapNodeDlg,
            {0, 0, 130, 55, 380, 370, "^f02MapNode Properties", 0, 22, g_mapNodeDlgItems});

// 004f6e9c: MAPNODE properties: lineColor / labelColor / nodeColor (r g b), justify mode (option 1 -> 2, option 2 -> 1),
// and labelX / labelY which the dialog edits in place through globals. The new colours are also stored in the
// defaults at 0x61307c..0x613084.
void __cdecl FettMapNode_EditProperties(FettObject *obj)
{
    FettMapNode *self = (FettMapNode *)obj;
    g_mapNodeDlg.callback = (void *)RE_CODE(0x004F7190);
    MAP_OBJ = obj;
    s32 c8r = self->lineColor & 0xff, c8g = (self->lineColor >> 8) & 0xff, c8b = (self->lineColor >> 16) & 0xff;
    s32 c0r = self->labelColor & 0xff, c0g = (self->labelColor >> 8) & 0xff, c0b = (self->labelColor >> 16) & 0xff;
    s32 c4r = self->nodeColor & 0xff, c4g = (self->nodeColor >> 8) & 0xff, c4b = (self->nodeColor >> 16) & 0xff;
    RE_GLOBAL(0x0066C6A4, s32) = self->labelX;
    RE_GLOBAL(0x0066C6A8, s32) = self->labelY;
    RE_GLOBAL(0x0066C6A0, s32) = (self->options & 1) ? 2 : ((self->options & 2) != 0);
    g_mapNodeDlgItems[19].value = &c8r;
    g_mapNodeDlgItems[20].value = &c8g;
    g_mapNodeDlgItems[21].value = &c8b;
    g_mapNodeDlgItems[9].value = &c0r;
    g_mapNodeDlgItems[10].value = &c0g;
    g_mapNodeDlgItems[11].value = &c0b;
    g_mapNodeDlgItems[14].value = &c4r;
    g_mapNodeDlgItems[15].value = &c4g;
    g_mapNodeDlgItems[16].value = &c4b;
    g_mapNodeDlgItems[4].value = RE_ARRAY(0x0066C6A0, s32);
    g_mapNodeDlgItems[5].value = RE_ARRAY(0x0066C6A4, s32);
    g_mapNodeDlgItems[6].value = RE_ARRAY(0x0066C6A8, s32);
    if (((s32(__cdecl *)(void *, void *))g_guiSvc_m[0x98 / 4])(0, &g_mapNodeDlg) == 0) {
        self->labelX = RE_GLOBAL(0x0066C6A4, s32);
        self->labelY = RE_GLOBAL(0x0066C6A8, s32);
        self->lineColor = RGB3(c8r, c8g, c8b);
        RE_GLOBAL(0x00613084, s32) = self->lineColor;
        self->labelColor = RGB3(c0r, c0g, c0b);
        RE_GLOBAL(0x0061307C, s32) = self->labelColor;
        self->nodeColor = RGB3(c4r, c4g, c4b);
        RE_GLOBAL(0x00613080, s32) = self->nodeColor;
        self->options &= ~3;
        if (RE_GLOBAL(0x0066C6A0, s32) == 1)
            self->options |= 2;
        else if (RE_GLOBAL(0x0066C6A0, s32) == 2)
            self->options |= 1;
    }
    FettMapNode_Refresh_m(obj, 1);
}
RE_HOOK(0x004F6E9C, FettMapNode_EditProperties);

RE_FUNC(0x004F7CFC, void, __cdecl, FettNavMap_Refresh_m, (FettObject *obj, s32 force));
#define NM_RGB(c, i) (((u32)(c) >> (8 * (i))) & 0xff)
#define NM_PACK(r, g, b) (((r) & 0xff) | (((g) & 0xff) << 8) | (((b) & 0xff) << 16) | (s32)0xff000000)

RE_VAR(0x00611710, DlgItem[43], g_navMapDlgItems);
RE_VAR_DATA(0x00611710, 0xf74, DlgItem[43], g_navMapDlgItems, {
    {0, {0}, 0, "^f01Set Map...", 0, 0, 360, 250, 140, 25, 0, 1, .choices = (const char **)'s'},
    {0, {0}, 0, "^f01Set Node...", 0, 0, 360, 280, 140, 25, 0, 1, .choices = (const char **)'n'},
    {0, {0}, 0, "^f01Animation...", 0, 0, 360, 310, 140, 25, 0, 1, .choices = (const char **)'a'},
    {7, {0}, 0, "", 0, 0, 5, 5, 170, 90},
    {6, {0}, 0, "^f02Text", 10, 8, 10, 8, 0, 0},
    {1, {0}, 0, "R: %03ld", 130, 30, 10, 30, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 130, 50, 10, 50, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 130, 70, 10, 70, 110, 18, 0, 255},
    {7, {0}, 0, "", 0, 0, 180, 5, 170, 90},
    {6, {0}, 0, "^f02Highlighted Text", 185, 8, 185, 8, 0, 0},
    {1, {0}, 0, "R: %03ld", 305, 30, 185, 30, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 305, 50, 185, 50, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 305, 70, 185, 70, 110, 18, 0, 255},
    {7, {0}, 0, "", 0, 0, 5, 100, 170, 90},
    {6, {0}, 0, "^f02Nodes", 10, 103, 10, 103, 0, 0},
    {1, {0}, 0, "R: %03ld", 130, 125, 10, 125, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 130, 145, 10, 145, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 130, 165, 10, 165, 110, 18, 0, 255},
    {7, {0}, 0, "", 0, 0, 180, 100, 170, 90},
    {6, {0}, 0, "^f02Highlighted Nodes", 185, 103, 185, 103, 0, 0},
    {1, {0}, 0, "R: %03ld", 305, 125, 185, 125, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 305, 145, 185, 145, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 305, 165, 185, 165, 110, 18, 0, 255},
    {7, {0}, 0, "", 0, 0, 5, 195, 170, 110},
    {6, {0}, 0, "^f02Links", 10, 198, 10, 198, 0, 0},
    {1, {0}, 0, "R: %03ld", 130, 220, 10, 220, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 130, 240, 10, 240, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 130, 260, 10, 260, 110, 18, 0, 255},
    {7, {0}, 0, "", 0, 0, 355, 5, 170, 235},
    {6, {0}, 0, "^f02Border", 360, 8, 360, 8, 0, 0},
    {4, {0}, 0, "^f01Style:", 360, 23, 360, 40, 140, 25,
     .choices = (const char *[]){"^f01Flat", "^f01Bevel Out", "^f01Bevel In", "^f01Push Button"}, .choiceCount = 4},
    {1, {0}, 0, "^f01Thickness: %ld  ", 360, 67, 360, 85, 140, 18, 0, 50},
    {1, {0}, 0, "^f01Spacing: %ld  ", 360, 112, 360, 130, 140, 18, 0, 50},
    {1, {0}, 0, "R: %03ld", 480, 160, 360, 160, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 480, 180, 360, 180, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 480, 200, 360, 200, 110, 18, 0, 255},
    {1, {0}, 0, "A: %03ld", 480, 220, 360, 220, 110, 18, 0, 255},
    {7, {0}, 0, "", 0, 0, 180, 195, 170, 110},
    {6, {0}, 0, "^f02Background", 185, 198, 185, 198, 0, 0},
    {1, {0}, 0, "R: %03ld", 305, 220, 185, 220, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 305, 240, 185, 240, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 305, 260, 185, 260, 110, 18, 0, 255},
    {1, {0}, 0, "A: %03ld", 305, 280, 185, 280, 110, 18, 0, 255},
});
RE_VAR(0x00612688, DlgTemplate, g_navMapDlg);
RE_VAR_DATA(0x00612688, 0x30, DlgTemplate, g_navMapDlg,
            {0, 0, 50, 40, 540, 400, "^f02MapNode Properties", 0, 43, g_navMapDlgItems});

// 004f9458: NAVMAP properties (static template 0x612688, mode callback FettRadio_EditMode 0x4f9910). Edits the
// five opaque colours of the map (r g b each), the border style (object flags bits 9..11), thickness borderWidth, spacing
// borderGap, and the border and background colours borderColor / backColor with alpha. Refreshes the map afterwards when accepted.
void __cdecl FettNavMap_EditProperties(FettObject *obj)
{
    FettNavMap *self = (FettNavMap *)obj;
    g_navMapDlg.callback = (void *)RE_CODE(0x004F9910);
    g_mapEditObj = obj;
    s32 c324[3], c328[3], c334[3], c32c[3], c330[3];
    s32 c6c[4], c74[4];
    for (s32 i = 0; i < 3; i++) {
        c324[i] = NM_RGB(self->labelColor, i);
        c328[i] = NM_RGB(self->centerLabelColor, i);
        c334[i] = NM_RGB(self->lineColor, i);
        c32c[i] = NM_RGB(self->nodeColor, i);
        c330[i] = NM_RGB(self->centerNodeColor, i);
    }
    for (s32 i = 0; i < 4; i++) {
        c6c[i] = NM_RGB(obj->borderColor, i);
        c74[i] = NM_RGB(obj->backColor, i);
    }
    s32 shade = (obj->flags & 0xe00) >> 9;
    s32 v64 = obj->borderWidth, v68 = obj->borderGap;
    g_navMapDlgItems[5].value = &c324[0];
    g_navMapDlgItems[6].value = &c324[1];
    g_navMapDlgItems[7].value = &c324[2];
    g_navMapDlgItems[10].value = &c328[0];
    g_navMapDlgItems[11].value = &c328[1];
    g_navMapDlgItems[12].value = &c328[2];
    g_navMapDlgItems[25].value = &c334[0];
    g_navMapDlgItems[26].value = &c334[1];
    g_navMapDlgItems[27].value = &c334[2];
    g_navMapDlgItems[15].value = &c32c[0];
    g_navMapDlgItems[16].value = &c32c[1];
    g_navMapDlgItems[17].value = &c32c[2];
    g_navMapDlgItems[20].value = &c330[0];
    g_navMapDlgItems[21].value = &c330[1];
    g_navMapDlgItems[22].value = &c330[2];
    g_navMapDlgItems[30].value = &shade;
    g_navMapDlgItems[31].value = &v64;
    g_navMapDlgItems[32].value = &v68;
    g_navMapDlgItems[33].value = &c6c[0];
    g_navMapDlgItems[34].value = &c6c[1];
    g_navMapDlgItems[35].value = &c6c[2];
    g_navMapDlgItems[36].value = &c6c[3];
    g_navMapDlgItems[39].value = &c74[0];
    g_navMapDlgItems[40].value = &c74[1];
    g_navMapDlgItems[41].value = &c74[2];
    g_navMapDlgItems[42].value = &c74[3];
    if (((s32(__cdecl *)(void *, void *))g_guiSvc_m[0x98 / 4])(0, &g_navMapDlg) != 0)
        return;
    self->labelColor = NM_PACK(c324[0], c324[1], c324[2]);
    self->centerLabelColor = NM_PACK(c328[0], c328[1], c328[2]);
    self->lineColor = NM_PACK(c334[0], c334[1], c334[2]);
    self->nodeColor = NM_PACK(c32c[0], c32c[1], c32c[2]);
    self->centerNodeColor = NM_PACK(c330[0], c330[1], c330[2]);
    obj->flags &= ~0xe00;
    obj->flags |= (shade << 9) & 0xe00;
    obj->borderWidth = v64;
    obj->borderGap = v68;
    obj->borderColor = (c6c[0] & 0xff) | ((c6c[1] & 0xff) << 8) | ((c6c[2] & 0xff) << 16) | ((c6c[3] & 0xff) << 24);
    obj->backColor = (c74[0] & 0xff) | ((c74[1] & 0xff) << 8) | ((c74[2] & 0xff) << 16) | ((c74[3] & 0xff) << 24);
    FettNavMap_Refresh_m(obj, 1);
}
RE_HOOK(0x004F9458, FettNavMap_EditProperties);
