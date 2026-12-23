// Fett/source/*: LECMODULE register / unregister entry points of the shell modules (swe_<class>,
// their debug interfaces, services). Each Register stores the LecShare host and its config string
// and publishes the module's tables; Unregister withdraws them again.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
//
// The names published here are original .data, since publishing strips the blanks from them in place.
#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"
#include "Libs/insane/source/image/image.h"
RE_VAR(0x006596E4, LecShareHost *, g_objectHost);
RE_VAR_DEF(0x006596E4, 0x4, LecShareHost *, g_objectHost);
RE_VAR(0x006599E0, LecShareHost *, g_linkDebugHost);
RE_VAR_DEF(0x006599E0, 0x4, LecShareHost *, g_linkDebugHost);
RE_VAR(0x00669A34, LecShareHost *, g_dbgHost);
RE_VAR(0x006C52A8, LecShareHost *, g_wtgaHost);
RE_VAR(0x006C52AC, void *, ImgWriteTga_param);
RE_VAR(0x006C52BC, LecShareHost *, ImgWriteAuto_host);
RE_VAR(0x006C52C0, void *, ImgWriteAuto_param);
RE_VAR(0x006C53B4, LecShareHost *, ImgTga_host);
RE_VAR(0x006C53B8, void *, ImgTga_param);
RE_VAR(0x006C53CC, LecShareHost *, ImgBm_host);
RE_VAR(0x006C53D0, void *, ImgBm_param);
RE_VAR(0x006C53E0, LecShareHost *, g_gifHost);
RE_VAR(0x006C53E4, void *, ImgGif_param);
RE_VAR(0x006C53F4, LecShareHost *, ImgPcx_host);
RE_VAR(0x006C53F8, void *, ImgPcx_param);
RE_VAR(0x006C5408, LecShareHost *, ImgFlic_host);
RE_VAR(0x006C540C, void *, ImgFlic_param);
RE_VAR(0x006C5420, LecShareHost *, ImgIlbm_host);
RE_VAR(0x006C5BF8, void *, ImgIlbm_param);
RE_VAR(0x006C5C08, LecShareHost *, ImgAuto_host);
RE_VAR(0x006C5C0C, void *, ImgAuto_param);
RE_VAR(0x0072B560, LecShareHost *, g_guiHost);
RE_VAR(0x00659838, void *, g_objectParam);
RE_VAR_DEF(0x00659838, 0x4, void *, g_objectParam);
RE_VAR(0x006599F8, void *, g_linkParam);
RE_VAR(0x006599B0, void *[8], g_linkAnimSvc);
RE_VAR_DEF(0x006599F8, 0x4, void *, g_linkParam);
RE_VAR(0x00669AE0, void *, g_dbgParam);
RE_VAR_DEF(0x00669AE0, 0x4, void *, g_dbgParam);
RE_VAR(0x00669B00, LecShareHost *, g_animHost);
RE_VAR_DEF(0x00669B00, 0x4, LecShareHost *, g_animHost);
RE_VAR(0x00669BD0, void *, g_animParam);
RE_VAR_DEF(0x00669BD0, 0x4, void *, g_animParam);
RE_VAR(0x0066AF68, LecShareHost *, g_scrollHost);
RE_VAR_DEF(0x0066AF68, 0x4, LecShareHost *, g_scrollHost);
RE_VAR(0x0066AF6C, void *, g_scrollParam);
RE_VAR_DEF(0x0066AF6C, 0x4, void *, g_scrollParam);
RE_VAR(0x0066C544, LecShareHost *, g_mapHost);
RE_VAR_DEF(0x0066C544, 0x4, LecShareHost *, g_mapHost);
RE_VAR(0x0066C548, void *, g_mapParam);
RE_VAR_DEF(0x0066C548, 0x4, void *, g_mapParam);
RE_VAR(0x0066C6B8, LecShareHost *, g_radioHost);
RE_VAR_DEF(0x0066C6B8, 0x4, LecShareHost *, g_radioHost);
RE_VAR(0x0066EDD0, void *, g_radioParam);
RE_VAR_DEF(0x0066EDD0, 0x4, void *, g_radioParam);
RE_VAR(0x0066EDF0, LecShareHost *, g_arrowHost);
RE_VAR_DEF(0x0066EDF0, 0x4, LecShareHost *, g_arrowHost);
RE_VAR(0x00670184, void *, g_arrowParam);
RE_VAR_DEF(0x00670184, 0x4, void *, g_arrowParam);
RE_VAR(0x00670198, LecShareHost *, g_fieldHost);
RE_VAR_DEF(0x00670198, 0x4, LecShareHost *, g_fieldHost);
RE_VAR(0x00670268, void *, g_fieldParam);
RE_VAR_DEF(0x00670268, 0x4, void *, g_fieldParam);
RE_VAR(0x00672988, LecShareHost *, g_textObjHost);
RE_VAR_DEF(0x00672988, 0x4, LecShareHost *, g_textObjHost);
RE_VAR(0x00672990, void *, g_textObjParam);
RE_VAR_DEF(0x00672990, 0x4, void *, g_textObjParam);
RE_VAR(0x006729C8, LecShareHost *, g_graphicHost);
RE_VAR_DEF(0x006729C8, 0x4, LecShareHost *, g_graphicHost);
RE_VAR(0x006A5E4C, void *, g_graphicParam);
RE_VAR_DEF(0x006A5E4C, 0x4, void *, g_graphicParam);

#define NAME(a) ((char *)(a))

// The tables that are published (values at the end of the file): a module's Register, Unregister, Startup and Shutdown,
// and the 19 slots of a class (FettScrObjVtbl)
RE_VAR(0x0060E298, void *[4], g_objectModule);
RE_VAR(0x0060E8D8, void *[4], g_linkModule);
RE_VAR(0x0060E8E8, void *[3], g_linkDebugTable);
RE_VAR(0x0060EC48, void *[4], g_debugModule);
RE_VAR(0x0060ED58, void *[4], g_animModule);
RE_VAR(0x0060ED68, void *[19], g_animClass);
RE_VAR(0x00610BC8, void *[4], g_scrollModule);
RE_VAR(0x00610BD8, void *[19], g_scrollClass);
RE_VAR(0x00612FD0, void *[4], g_mapNodeModule);
RE_VAR(0x00612FE0, void *[19], g_mapNodeClass);
RE_VAR(0x00613030, void *[19], g_navMapClass);
RE_VAR(0x006141F0, void *[4], g_radioModule);
RE_VAR(0x00614200, void *[19], g_radioClass);
RE_VAR(0x00614D00, void *[4], g_arrowModule);
RE_VAR(0x00614D10, void *[19], g_arrowClass);
RE_VAR(0x00615190, void *[4], g_fieldModule);
RE_VAR(0x006151A0, void *[19], g_fieldClass);
RE_VAR(0x00617318, void *[4], g_fettTextModule);
RE_VAR(0x00617328, void *[19], g_textClass);
RE_VAR(0x00618AA0, void *[4], g_graphicModule);
RE_VAR(0x00618AB0, void *[19], g_graphicClass);

// 004ec790
s32 __cdecl FettObject_Register(LecShareHost *host, void *param)
{
    g_objectHost = host;
    g_objectParam = param;
    g_objectHost->Publish(NAME(RE_ADDR(0x0060E314)), g_objectModule);
    return 0;
}
RE_HOOK(0x004EC790, FettObject_Register);

// 004f1370
s32 __cdecl FettLink_Register(LecShareHost *host, void *param)
{
    g_linkDebugHost = host;
    g_linkParam = param;
    g_linkDebugHost->Publish(NAME(RE_ADDR(0x0060E8FC)), g_linkModule);
    g_linkDebugHost->Publish(NAME(RE_ADDR(0x0060E910)), (void *)g_linkAnimSvc);
    g_linkDebugHost->Publish(NAME(RE_ADDR(0x0060E928)), g_linkDebugTable);
    return 0;
}
RE_HOOK(0x004F1370, FettLink_Register);

// 004f26b0
s32 __cdecl FettDebug_Register(LecShareHost *host, void *param)
{
    g_dbgHost = host;
    g_dbgParam = param;
    g_dbgHost->Publish(NAME(RE_ADDR(0x0060EC58)), g_debugModule);
    return 0;
}
RE_HOOK(0x004F26B0, FettDebug_Register);

// 004f2c20
s32 __cdecl FettAnim_Register(LecShareHost *host, void *param)
{
    g_animHost = host;
    g_animParam = param;
    g_animHost->Publish(NAME(RE_ADDR(0x0060EE28)), g_animModule);
    g_animHost->Publish(NAME(RE_ADDR(0x0060EE3C)), g_animClass);
    return 0;
}
RE_HOOK(0x004F2C20, FettAnim_Register);

// 004f3ac0
s32 __cdecl FettScroll_Register(LecShareHost *host, void *param)
{
    g_scrollHost = host;
    g_scrollParam = param;
    g_scrollHost->Publish(NAME(RE_ADDR(0x00610C24)), g_scrollModule);
    g_scrollHost->Publish(NAME(RE_ADDR(0x00610C3C)), g_scrollClass);
    return 0;
}
RE_HOOK(0x004F3AC0, FettScroll_Register);

// 004f5bb0
s32 __cdecl FettMapNode_Register(LecShareHost *host, void *param)
{
    g_mapHost = host;
    g_mapParam = param;
    g_mapHost->Publish(NAME(RE_ADDR(0x006130EC)), g_mapNodeModule);
    g_mapHost->Publish(NAME(RE_ADDR(0x00613104)), g_mapNodeClass);
    g_mapHost->Publish(NAME(RE_ADDR(0x0061311C)), g_navMapClass);
    return 0;
}
RE_HOOK(0x004F5BB0, FettMapNode_Register);

// 004f9bb0
s32 __cdecl FettRadio_Register(LecShareHost *host, void *param)
{
    g_radioHost = host;
    g_radioParam = param;
    g_radioHost->Publish(NAME(RE_ADDR(0x00614284)), g_radioModule);
    g_radioHost->Publish(NAME(RE_ADDR(0x00614298)), g_radioClass);
    return 0;
}
RE_HOOK(0x004F9BB0, FettRadio_Register);

// 004fae40
s32 __cdecl FettArrow_Register(LecShareHost *host, void *param)
{
    g_arrowHost = host;
    g_arrowParam = param;
    g_arrowHost->Publish(NAME(RE_ADDR(0x00614FB8)), g_arrowModule);
    g_arrowHost->Publish(NAME(RE_ADDR(0x00614FCC)), g_arrowClass);
    return 0;
}
RE_HOOK(0x004FAE40, FettArrow_Register);

// 004fbfd0
s32 __cdecl FettField_Register(LecShareHost *host, void *param)
{
    g_fieldHost = host;
    g_fieldParam = param;
    g_fieldHost->Publish(NAME(RE_ADDR(0x006151EC)), g_fieldModule);
    g_fieldHost->Publish(NAME(RE_ADDR(0x00615204)), g_fieldClass);
    return 0;
}
RE_HOOK(0x004FBFD0, FettField_Register);

// 004fc5e0
s32 __cdecl FettText_Register(LecShareHost *host, void *param)
{
    g_textObjHost = host;
    g_textObjParam = param;
    g_textObjHost->Publish(NAME(RE_ADDR(0x0061737C)), g_fettTextModule);
    g_textObjHost->Publish(NAME(RE_ADDR(0x00617390)), g_textClass);
    return 0;
}
RE_HOOK(0x004FC5E0, FettText_Register);

// 004ff1f0
s32 __cdecl FettGraphic_Register(LecShareHost *host, void *param)
{
    g_graphicHost = host;
    g_graphicParam = param;
    g_graphicHost->Publish(NAME(RE_ADDR(0x00619140)), g_graphicModule);
    g_graphicHost->Publish(NAME(RE_ADDR(0x00619158)), g_graphicClass);
    return 0;
}
RE_HOOK(0x004FF1F0, FettGraphic_Register);

// 00536070
s32 __cdecl ImgWriteTga_Register(LecShareHost *host, void *param)
{
    g_wtgaHost = host;
    ImgWriteTga_param = param;
    g_wtgaHost->Publish(NAME(RE_ADDR(0x00635D0C)), g_imgWriteTgaModule);
    g_wtgaHost->Publish(NAME(RE_ADDR(0x00635D28)), g_imgWriteTgaTable);
    return 0;
}
RE_HOOK(0x00536070, ImgWriteTga_Register);

// 00536830
s32 __cdecl ImgWriteAuto_Register(LecShareHost *host, void *param)
{
    ImgWriteAuto_host = host;
    ImgWriteAuto_param = param;
    ImgWriteAuto_host->Publish(NAME(RE_ADDR(0x0063606C)), g_imgWriteAutoModule);
    ImgWriteAuto_host->Publish(NAME(RE_ADDR(0x00636088)), g_imgWriteAutoTable);
    return 0;
}
RE_HOOK(0x00536830, ImgWriteAuto_Register);

// 005374b0
s32 __cdecl ImgTga_Register(LecShareHost *host, void *param)
{
    ImgTga_host = host;
    ImgTga_param = param;
    ImgTga_host->Publish(NAME(RE_ADDR(0x006366A4)), g_imgTgaModule);
    ImgTga_host->Publish(NAME(RE_ADDR(0x006366C0)), g_imgTgaTable);
    return 0;
}
RE_HOOK(0x005374B0, ImgTga_Register);

// 005381f0
s32 __cdecl ImgBm_Register(LecShareHost *host, void *param)
{
    ImgBm_host = host;
    ImgBm_param = param;
    ImgBm_host->Publish(NAME(RE_ADDR(0x0063696C)), g_imgBmModule);
    ImgBm_host->Publish(NAME(RE_ADDR(0x00636984)), g_imgBmTable);
    return 0;
}
RE_HOOK(0x005381F0, ImgBm_Register);

// 005392f0
s32 __cdecl ImgGif_Register(LecShareHost *host, void *param)
{
    g_gifHost = host;
    ImgGif_param = param;
    g_gifHost->Publish(NAME(RE_ADDR(0x00636BD0)), g_imgGifModule);
    g_gifHost->Publish(NAME(RE_ADDR(0x00636BEC)), g_imgGifTable);
    return 0;
}
RE_HOOK(0x005392F0, ImgGif_Register);

// 00539d80
s32 __cdecl ImgPcx_Register(LecShareHost *host, void *param)
{
    ImgPcx_host = host;
    ImgPcx_param = param;
    ImgPcx_host->Publish(NAME(RE_ADDR(0x00636F1C)), g_imgPcxModule);
    ImgPcx_host->Publish(NAME(RE_ADDR(0x00636F38)), g_imgPcxTable);
    return 0;
}
RE_HOOK(0x00539D80, ImgPcx_Register);

// 0053a570
s32 __cdecl ImgFlic_Register(LecShareHost *host, void *param)
{
    ImgFlic_host = host;
    ImgFlic_param = param;
    ImgFlic_host->Publish(NAME(RE_ADDR(0x00637244)), g_imgFlicModule);
    ImgFlic_host->Publish(NAME(RE_ADDR(0x00637260)), g_imgFlicTable);
    return 0;
}
RE_HOOK(0x0053A570, ImgFlic_Register);

// 0053bb00
s32 __cdecl ImgIlbm_Register(LecShareHost *host, void *param)
{
    ImgIlbm_host = host;
    ImgIlbm_param = param;
    ImgIlbm_host->Publish(NAME(RE_ADDR(0x00637560)), g_imgIlbmModule);
    ImgIlbm_host->Publish(NAME(RE_ADDR(0x0063757C)), g_imgIlbmTable);
    return 0;
}
RE_HOOK(0x0053BB00, ImgIlbm_Register);

// 0053c9a0
s32 __cdecl ImgAuto_Register(LecShareHost *host, void *param)
{
    ImgAuto_host = host;
    ImgAuto_param = param;
    ImgAuto_host->Publish(NAME(RE_ADDR(0x0063792C)), g_imgAutoModule);
    ImgAuto_host->Publish(NAME(RE_ADDR(0x00637948)), g_imgAutoTable);
    return 0;
}
RE_HOOK(0x0053C9A0, ImgAuto_Register);

// 004f13c6
void __cdecl FettLink_Unregister(void)
{
    g_linkDebugHost->Unpublish(NAME(RE_ADDR(0x0060E940)));
    g_linkDebugHost->Unpublish(NAME(RE_ADDR(0x0060E958)));
    g_linkDebugHost->Unpublish(NAME(RE_ADDR(0x0060E96C)));
}
RE_HOOK(0x004F13C6, FettLink_Unregister);

// 004f2c61
void __cdecl FettAnim_Unregister(void)
{
    g_animHost->Unpublish(NAME(RE_ADDR(0x0060EE4C)));
    g_animHost->Unpublish(NAME(RE_ADDR(0x0060EE5C)));
}
RE_HOOK(0x004F2C61, FettAnim_Unregister);

// 004f3b01
void __cdecl FettScroll_Unregister(void)
{
    g_scrollHost->Unpublish(NAME(RE_ADDR(0x00610C50)));
    g_scrollHost->Unpublish(NAME(RE_ADDR(0x00610C64)));
}
RE_HOOK(0x004F3B01, FettScroll_Unregister);

// 004f5c06
void __cdecl FettMapNode_Unregister(void)
{
    g_mapHost->Unpublish(NAME(RE_ADDR(0x00613134)));
    g_mapHost->Unpublish(NAME(RE_ADDR(0x0061314C)));
    g_mapHost->Unpublish(NAME(RE_ADDR(0x00613164)));
}
RE_HOOK(0x004F5C06, FettMapNode_Unregister);

// 004f9bf1
void __cdecl FettRadio_Unregister(void)
{
    g_radioHost->Unpublish(NAME(RE_ADDR(0x006142A8)));
    g_radioHost->Unpublish(NAME(RE_ADDR(0x006142B8)));
}
RE_HOOK(0x004F9BF1, FettRadio_Unregister);

// 004fae81
void __cdecl FettArrow_Unregister(void)
{
    g_arrowHost->Unpublish(NAME(RE_ADDR(0x00614FDC)));
    g_arrowHost->Unpublish(NAME(RE_ADDR(0x00614FEC)));
}
RE_HOOK(0x004FAE81, FettArrow_Unregister);

// 004fc011
void __cdecl FettField_Unregister(void)
{
    g_fieldHost->Unpublish(NAME(RE_ADDR(0x00615218)));
    g_fieldHost->Unpublish(NAME(RE_ADDR(0x0061522C)));
}
RE_HOOK(0x004FC011, FettField_Unregister);

// 004fc621
void __cdecl FettText_Unregister(void)
{
    g_textObjHost->Unpublish(NAME(RE_ADDR(0x006173A0)));
    g_textObjHost->Unpublish(NAME(RE_ADDR(0x006173B0)));
}
RE_HOOK(0x004FC621, FettText_Unregister);

// 004ff231
void __cdecl FettGraphic_Unregister(void)
{
    g_graphicHost->Unpublish(NAME(RE_ADDR(0x0061916C)));
    g_graphicHost->Unpublish(NAME(RE_ADDR(0x00619180)));
}
RE_HOOK(0x004FF231, FettGraphic_Unregister);

// 005360b1
void __cdecl ImgWriteTga_Unregister(void)
{
    g_wtgaHost->Unpublish(NAME(RE_ADDR(0x00635D40)));
    g_wtgaHost->Unpublish(NAME(RE_ADDR(0x00635D58)));
}
RE_HOOK(0x005360B1, ImgWriteTga_Unregister);

// 00536871
void __cdecl ImgWriteAuto_Unregister(void)
{
    ImgWriteAuto_host->Unpublish(NAME(RE_ADDR(0x006360A0)));
    ImgWriteAuto_host->Unpublish(NAME(RE_ADDR(0x006360B8)));
}
RE_HOOK(0x00536871, ImgWriteAuto_Unregister);

// 005374f1
void __cdecl ImgTga_Unregister(void)
{
    ImgTga_host->Unpublish(NAME(RE_ADDR(0x006366D4)));
    ImgTga_host->Unpublish(NAME(RE_ADDR(0x006366E8)));
}
RE_HOOK(0x005374F1, ImgTga_Unregister);

// 00538231
void __cdecl ImgBm_Unregister(void)
{
    ImgBm_host->Unpublish(NAME(RE_ADDR(0x00636998)));
    ImgBm_host->Unpublish(NAME(RE_ADDR(0x006369AC)));
}
RE_HOOK(0x00538231, ImgBm_Unregister);

// 00539331
void __cdecl ImgGif_Unregister(void)
{
    g_gifHost->Unpublish(NAME(RE_ADDR(0x00636C00)));
    g_gifHost->Unpublish(NAME(RE_ADDR(0x00636C14)));
}
RE_HOOK(0x00539331, ImgGif_Unregister);

// 00539dc1
void __cdecl ImgPcx_Unregister(void)
{
    ImgPcx_host->Unpublish(NAME(RE_ADDR(0x00636F4C)));
    ImgPcx_host->Unpublish(NAME(RE_ADDR(0x00636F60)));
}
RE_HOOK(0x00539DC1, ImgPcx_Unregister);

// 0053a5b1
void __cdecl ImgFlic_Unregister(void)
{
    ImgFlic_host->Unpublish(NAME(RE_ADDR(0x00637278)));
    ImgFlic_host->Unpublish(NAME(RE_ADDR(0x00637290)));
}
RE_HOOK(0x0053A5B1, ImgFlic_Unregister);

// 0053bb41
void __cdecl ImgIlbm_Unregister(void)
{
    ImgIlbm_host->Unpublish(NAME(RE_ADDR(0x00637594)));
    ImgIlbm_host->Unpublish(NAME(RE_ADDR(0x006375AC)));
}
RE_HOOK(0x0053BB41, ImgIlbm_Unregister);

// 0053c9e1
void __cdecl ImgAuto_Unregister(void)
{
    ImgAuto_host->Unpublish(NAME(RE_ADDR(0x00637960)));
    ImgAuto_host->Unpublish(NAME(RE_ADDR(0x00637978)));
}
RE_HOOK(0x0053C9E1, ImgAuto_Unregister);

// 00556777
void __cdecl Gui_Unregister(void)
{
    g_guiHost->Unpublish(NAME(RE_ADDR(0x0063A50C)));
    g_guiHost->Unpublish(NAME(RE_ADDR(0x0063A51C)));
    g_guiHost->Unpublish(NAME(RE_ADDR(0x0063A528)));
}
RE_HOOK(0x00556777, Gui_Unregister);

// ---- the published tables --------------------------------------------------------------------------
RE_FUNC(0x004EC7BD, void, __cdecl, FettObject_Unregister, (void));
RE_FUNC(0x004EC7D2, void, __cdecl, FettObject_Startup, (void));
RE_FUNC(0x004EC7DC, void, __cdecl, FettObject_Shutdown, (void));
RE_FUNC(0x004F13FD, void, __cdecl, FettLink_Startup, (void));
RE_FUNC(0x004F1476, void, __cdecl, FettLink_Shutdown, (void));
RE_FUNC(0x004F265A, void, __cdecl, FettLink_DebugDescribe, (void));
RE_FUNC(0x004F2696, void, __cdecl, FettLink_DebugSetFlags, (void));
RE_FUNC(0x004F26A3, void, __cdecl, FettLink_DebugGetFlags, (void));
RE_FUNC(0x004F26DD, void, __cdecl, FettDebug_Unregister, (void));
RE_FUNC(0x004F26F2, void, __cdecl, FettDebug_Startup, (void));
RE_FUNC(0x004F2872, void, __cdecl, FettDebug_Shutdown, (void));
RE_FUNC(0x004F2C87, void, __cdecl, FettAnim_Startup, (void));
RE_FUNC(0x004F2C8E, void, __cdecl, FettAnim_Shutdown, (void));
RE_FUNC(0x004F2C93, void, __cdecl, FettAnim_Describe, (void));
RE_FUNC(0x004F2CF8, void, __cdecl, FettAnim_Create, (void));
RE_FUNC(0x004F2D80, void, __cdecl, FettAnim_Destroy, (void));
RE_FUNC(0x004F2E21, void, __cdecl, FettAnim_ReadScript, (void));
RE_FUNC(0x004F2FAB, void, __cdecl, FettAnim_WriteScript, (void));
RE_FUNC(0x004F30E4, void, __cdecl, FettAnim_Slot5, (void));
RE_FUNC(0x004F30E9, void, __cdecl, FettAnim_Slot6, (void));
RE_FUNC(0x004F30EE, void, __cdecl, FettAnim_Slot7, (void));
RE_FUNC(0x004F30FC, void, __cdecl, FettAnim_Refresh, (void));
RE_FUNC(0x004F3201, void, __cdecl, FettAnim_Layout, (void));
RE_FUNC(0x004F3412, void, __cdecl, FettAnim_Draw, (void));
RE_FUNC(0x004F3630, void, __cdecl, FettAnim_EditText, (void));
RE_FUNC(0x004F3643, void, __cdecl, FettAnim_EditProperties, (void));
RE_FUNC(0x004F3806, void, __cdecl, FettAnim_ChooseFileDialog, (void));
RE_FUNC(0x004F389B, void, __cdecl, FettAnim_Slot14, (void));
RE_FUNC(0x004F38A0, void, __cdecl, FettAnim_ResizeQuery, (void));
RE_FUNC(0x004F38A7, void, __cdecl, FettAnim_MouseEvent, (void));
RE_FUNC(0x004F38AE, void, __cdecl, FettAnim_SetValue, (void));
RE_FUNC(0x004F3976, void, __cdecl, FettAnim_GetValue, (void));
RE_FUNC(0x004F3B27, void, __cdecl, FettScroll_Startup, (void));
RE_FUNC(0x004F3B2E, void, __cdecl, FettScroll_Shutdown, (void));
RE_FUNC(0x004F3B33, void, __cdecl, FettScroll_Describe, (void));
RE_FUNC(0x004F3B98, void, __cdecl, FettScroll_Create, (void));
RE_FUNC(0x004F3C65, void, __cdecl, FettScroll_Destroy, (void));
RE_FUNC(0x004F3D22, void, __cdecl, FettScroll_ReadScript, (void));
RE_FUNC(0x004F3EBD, void, __cdecl, FettScroll_WriteScript, (void));
RE_FUNC(0x004F4033, void, __cdecl, FettScroll_Slot5, (void));
RE_FUNC(0x004F4038, void, __cdecl, FettScroll_Slot6, (void));
RE_FUNC(0x004F403D, void, __cdecl, FettScroll_Slot7, (void));
RE_FUNC(0x004F4042, void, __cdecl, FettScroll_Refresh, (void));
RE_FUNC(0x004F4757, void, __cdecl, FettScroll_Layout, (void));
RE_FUNC(0x004F499B, void, __cdecl, FettScroll_Draw, (void));
RE_FUNC(0x004F4E08, void, __cdecl, FettScroll_EditText, (void));
RE_FUNC(0x004F4E7E, void, __cdecl, FettScroll_EditProperties, (void));
RE_FUNC(0x004F571A, void, __cdecl, FettScroll_Slot13, (void));
RE_FUNC(0x004F571F, void, __cdecl, FettScroll_Slot14, (void));
RE_FUNC(0x004F5724, void, __cdecl, FettScroll_ResizeQuery, (void));
RE_FUNC(0x004F572B, void, __cdecl, FettScroll_MouseEvent, (void));
RE_FUNC(0x004F57C0, void, __cdecl, FettScroll_SetValue, (void));
RE_FUNC(0x004F5B1B, void, __cdecl, FettScroll_GetValue, (void));
RE_FUNC(0x004F5C3D, void, __cdecl, FettMapNode_Startup, (void));
RE_FUNC(0x004F5C72, void, __cdecl, FettMapNode_Shutdown, (void));
RE_FUNC(0x004F5C77, void, __cdecl, FettMapNode_Describe, (void));
RE_FUNC(0x004F5CDC, void, __cdecl, FettMapNode_Create, (void));
RE_FUNC(0x004F5E11, void, __cdecl, FettMapNode_Destroy, (void));
RE_FUNC(0x004F5EAB, void, __cdecl, FettMapNode_ReadScript, (void));
RE_FUNC(0x004F6080, void, __cdecl, FettMapNode_WriteScript, (void));
RE_FUNC(0x004F6239, void, __cdecl, FettMapNode_Slot5, (void));
RE_FUNC(0x004F623E, void, __cdecl, FettMapNode_Slot6, (void));
RE_FUNC(0x004F6243, void, __cdecl, FettMapNode_Slot7, (void));
RE_FUNC(0x004F6251, void, __cdecl, FettMapNode_Refresh, (void));
RE_FUNC(0x004F665C, void, __cdecl, FettMapNode_Layout, (void));
RE_FUNC(0x004F6B3B, void, __cdecl, FettMapNode_Draw, (void));
RE_FUNC(0x004F6D29, void, __cdecl, FettMapNode_EditText, (void));
RE_FUNC(0x004F6E9C, void, __cdecl, FettMapNode_EditProperties, (void));
RE_FUNC(0x004F7638, void, __cdecl, FettMapNode_Slot13, (void));
RE_FUNC(0x004F763D, void, __cdecl, FettMapNode_Slot14, (void));
RE_FUNC(0x004F7642, void, __cdecl, FettMapNode_ResizeQuery, (void));
RE_FUNC(0x004F7650, void, __cdecl, FettMapNode_MouseEvent, (void));
RE_FUNC(0x004F7657, void, __cdecl, FettMapNode_SetValue, (void));
RE_FUNC(0x004F765E, void, __cdecl, FettMapNode_GetValue, (void));
RE_FUNC(0x004F7665, void, __cdecl, FettNavMap_Describe, (void));
RE_FUNC(0x004F76CA, void, __cdecl, FettNavMap_Create, (void));
RE_FUNC(0x004F7875, void, __cdecl, FettNavMap_Destroy, (void));
RE_FUNC(0x004F797E, void, __cdecl, FettNavMap_ReadScript, (void));
RE_FUNC(0x004F7B6F, void, __cdecl, FettNavMap_WriteScript, (void));
RE_FUNC(0x004F7CE4, void, __cdecl, FettNavMap_Slot5, (void));
RE_FUNC(0x004F7CE9, void, __cdecl, FettNavMap_Slot6, (void));
RE_FUNC(0x004F7CEE, void, __cdecl, FettNavMap_Slot7, (void));
RE_FUNC(0x004F7CFC, void, __cdecl, FettNavMap_Refresh, (void));
RE_FUNC(0x004F803D, void, __cdecl, FettNavMap_Layout, (void));
RE_FUNC(0x004F82B7, void, __cdecl, FettNavMap_Draw, (void));
RE_FUNC(0x004F940E, void, __cdecl, FettNavMap_EditText, (void));
RE_FUNC(0x004F9458, void, __cdecl, FettNavMap_EditProperties, (void));
RE_FUNC(0x004F9A87, void, __cdecl, FettNavMap_ChooseFileDialog, (void));
RE_FUNC(0x004F9AFE, void, __cdecl, FettNavMap_Slot14, (void));
RE_FUNC(0x004F9B03, void, __cdecl, FettNavMap_ResizeQuery, (void));
RE_FUNC(0x004F9B0A, void, __cdecl, FettNavMap_MouseEvent, (void));
RE_FUNC(0x004F9B11, void, __cdecl, FettNavMap_SetValue, (void));
RE_FUNC(0x004F9B18, void, __cdecl, FettNavMap_GetValue, (void));
RE_FUNC(0x004F9C17, void, __cdecl, FettRadio_Startup, (void));
RE_FUNC(0x004F9C1E, void, __cdecl, FettRadio_Shutdown, (void));
RE_FUNC(0x004F9C23, void, __cdecl, FettRadio_Describe, (void));
RE_FUNC(0x004F9C88, void, __cdecl, FettRadio_Create, (void));
RE_FUNC(0x004F9D51, void, __cdecl, FettRadio_Destroy, (void));
RE_FUNC(0x004F9E13, void, __cdecl, FettRadio_ReadScript, (void));
RE_FUNC(0x004FA0DD, void, __cdecl, FettRadio_WriteScript, (void));
RE_FUNC(0x004FA27B, void, __cdecl, FettRadio_Slot5, (void));
RE_FUNC(0x004FA280, void, __cdecl, FettRadio_Slot6, (void));
RE_FUNC(0x004FA285, void, __cdecl, FettRadio_Slot7, (void));
RE_FUNC(0x004FA28A, void, __cdecl, FettRadio_Refresh, (void));
RE_FUNC(0x004FA5DF, void, __cdecl, FettRadio_Layout, (void));
RE_FUNC(0x004FA683, void, __cdecl, FettRadio_Draw, (void));
RE_FUNC(0x004FA944, void, __cdecl, FettRadio_EditText, (void));
RE_FUNC(0x004FA9A8, void, __cdecl, FettRadio_EditProperties, (void));
RE_FUNC(0x004FAD1D, void, __cdecl, FettRadio_Slot13, (void));
RE_FUNC(0x004FAD22, void, __cdecl, FettRadio_Slot14, (void));
RE_FUNC(0x004FAD27, void, __cdecl, FettRadio_ResizeQuery, (void));
RE_FUNC(0x004FAD2E, void, __cdecl, FettRadio_MouseEvent, (void));
RE_FUNC(0x004FADE4, void, __cdecl, FettRadio_SetValue, (void));
RE_FUNC(0x004FAE1B, void, __cdecl, FettRadio_GetValue, (void));
RE_FUNC(0x004FAEA7, void, __cdecl, FettArrow_Startup, (void));
RE_FUNC(0x004FAEAE, void, __cdecl, FettArrow_Shutdown, (void));
RE_FUNC(0x004FAEB3, void, __cdecl, FettArrow_Describe, (void));
RE_FUNC(0x004FAF18, void, __cdecl, FettArrow_Create, (void));
RE_FUNC(0x004FAFBF, void, __cdecl, FettArrow_Destroy, (void));
RE_FUNC(0x004FB03A, void, __cdecl, FettArrow_ReadScript, (void));
RE_FUNC(0x004FB0FD, void, __cdecl, FettArrow_WriteScript, (void));
RE_FUNC(0x004FB1D4, void, __cdecl, FettArrow_Slot5, (void));
RE_FUNC(0x004FB1D9, void, __cdecl, FettArrow_Slot6, (void));
RE_FUNC(0x004FB1DE, void, __cdecl, FettArrow_Slot7, (void));
RE_FUNC(0x004FB1E3, void, __cdecl, FettArrow_Refresh, (void));
RE_FUNC(0x004FB1E8, void, __cdecl, FettArrow_Layout, (void));
RE_FUNC(0x004FB2B4, void, __cdecl, FettArrow_Draw, (void));
RE_FUNC(0x004FBCD6, void, __cdecl, FettArrow_EditText, (void));
RE_FUNC(0x004FBCDB, void, __cdecl, FettArrow_EditProperties, (void));
RE_FUNC(0x004FBFA2, void, __cdecl, FettArrow_Slot13, (void));
RE_FUNC(0x004FBFA7, void, __cdecl, FettArrow_Slot14, (void));
RE_FUNC(0x004FBFAC, void, __cdecl, FettArrow_ResizeQuery, (void));
RE_FUNC(0x004FBFB3, void, __cdecl, FettArrow_MouseEvent, (void));
RE_FUNC(0x004FBFBA, void, __cdecl, FettArrow_SetValue, (void));
RE_FUNC(0x004FBFC1, void, __cdecl, FettArrow_GetValue, (void));
RE_FUNC(0x004FC037, void, __cdecl, FettField_Startup, (void));
RE_FUNC(0x004FC03E, void, __cdecl, FettField_Shutdown, (void));
RE_FUNC(0x004FC043, void, __cdecl, FettField_Describe, (void));
RE_FUNC(0x004FC0A8, void, __cdecl, FettField_Create, (void));
RE_FUNC(0x004FC116, void, __cdecl, FettField_Destroy, (void));
RE_FUNC(0x004FC1B2, void, __cdecl, FettField_ReadScript, (void));
RE_FUNC(0x004FC252, void, __cdecl, FettField_WriteScript, (void));
RE_FUNC(0x004FC313, void, __cdecl, FettField_Slot5, (void));
RE_FUNC(0x004FC318, void, __cdecl, FettField_Slot6, (void));
RE_FUNC(0x004FC31D, void, __cdecl, FettField_Slot7, (void));
RE_FUNC(0x004FC32B, void, __cdecl, FettField_Refresh, (void));
RE_FUNC(0x004FC367, void, __cdecl, FettField_Layout, (void));
RE_FUNC(0x004FC39D, void, __cdecl, FettField_Draw, (void));
RE_FUNC(0x004FC4C5, void, __cdecl, FettField_EditText, (void));
RE_FUNC(0x004FC4D8, void, __cdecl, FettField_EditProperties, (void));
RE_FUNC(0x004FC534, void, __cdecl, FettField_Slot13, (void));
RE_FUNC(0x004FC539, void, __cdecl, FettField_Slot14, (void));
RE_FUNC(0x004FC53E, void, __cdecl, FettField_ResizeQuery, (void));
RE_FUNC(0x004FC545, void, __cdecl, FettField_MouseEvent, (void));
RE_FUNC(0x004FC54C, void, __cdecl, FettField_SetValue, (void));
RE_FUNC(0x004FC564, void, __cdecl, FettField_GetValue, (void));
RE_FUNC(0x004FC647, void, __cdecl, FettText_Startup, (void));
RE_FUNC(0x004FC64E, void, __cdecl, FettText_Shutdown, (void));
RE_FUNC(0x004FC653, void, __cdecl, FettText_Describe, (void));
RE_FUNC(0x004FC6B8, void, __cdecl, FettText_Create, (void));
RE_FUNC(0x004FC796, void, __cdecl, FettText_Destroy, (void));
RE_FUNC(0x004FC91D, void, __cdecl, FettText_ReadScript, (void));
RE_FUNC(0x004FCCC9, void, __cdecl, FettText_WriteScript, (void));
RE_FUNC(0x004FCEF9, void, __cdecl, FettText_Slot5, (void));
RE_FUNC(0x004FCF03, void, __cdecl, FettText_Slot6, (void));
RE_FUNC(0x004FCF08, void, __cdecl, FettText_Slot7, (void));
RE_FUNC(0x004FCF16, void, __cdecl, FettText_Refresh, (void));
RE_FUNC(0x004FD52A, void, __cdecl, FettText_Layout, (void));
RE_FUNC(0x004FD870, void, __cdecl, FettText_Draw, (void));
RE_FUNC(0x004FE063, void, __cdecl, FettText_EditText, (void));
RE_FUNC(0x004FE135, void, __cdecl, FettText_EditProperties, (void));
RE_FUNC(0x004FEC86, void, __cdecl, FettText_Slot13, (void));
RE_FUNC(0x004FEC8B, void, __cdecl, FettText_Slot14, (void));
RE_FUNC(0x004FEC90, void, __cdecl, FettText_ResizeQuery, (void));
RE_FUNC(0x004FEC97, void, __cdecl, FettText_MouseEvent, (void));
RE_FUNC(0x004FEC9E, void, __cdecl, FettText_SetValue, (void));
RE_FUNC(0x004FF076, void, __cdecl, FettText_GetValue, (void));
RE_FUNC(0x004FF257, void, __cdecl, FettGraphic_Startup, (void));
RE_FUNC(0x004FF347, void, __cdecl, FettGraphic_Shutdown, (void));
RE_FUNC(0x004FF351, void, __cdecl, FettGraphic_Describe, (void));
RE_FUNC(0x004FF3B6, void, __cdecl, FettGraphic_Create, (void));
RE_FUNC(0x004FF465, void, __cdecl, FettGraphic_Destroy, (void));
RE_FUNC(0x004FF501, void, __cdecl, FettGraphic_ReadScript, (void));
RE_FUNC(0x004FF71B, void, __cdecl, FettGraphic_WriteScript, (void));
RE_FUNC(0x004FF901, void, __cdecl, FettGraphic_Slot5, (void));
RE_FUNC(0x004FF906, void, __cdecl, FettGraphic_Slot6, (void));
RE_FUNC(0x004FF90B, void, __cdecl, FettGraphic_Slot7, (void));
RE_FUNC(0x004FF910, void, __cdecl, FettGraphic_Refresh, (void));
RE_FUNC(0x004FF94D, void, __cdecl, FettGraphic_Layout, (void));
RE_FUNC(0x004FFFD7, void, __cdecl, FettGraphic_Draw, (void));
RE_FUNC(0x0050037A, void, __cdecl, FettGraphic_EditText, (void));
RE_FUNC(0x005005F6, void, __cdecl, FettGraphic_EditProperties, (void));
RE_FUNC(0x00501111, void, __cdecl, FettGraphic_ChooseFileDialog, (void));
RE_FUNC(0x005011AB, void, __cdecl, FettGraphic_Slot14, (void));
RE_FUNC(0x005011B9, void, __cdecl, FettGraphic_ResizeQuery, (void));
RE_FUNC(0x005026DE, void, __cdecl, FettGraphic_MouseEvent, (void));
RE_FUNC(0x005026E5, void, __cdecl, FettGraphic_SetValue, (void));
RE_FUNC(0x00502D50, void, __cdecl, FettGraphic_GetValue, (void));

RE_VAR_DATA(0x0060E298, 0x10, void *[4], g_objectModule,
{
    (void *)FettObject_Register, (void *)FettObject_Unregister, (void *)FettObject_Startup, (void *)FettObject_Shutdown,
});

RE_VAR_DATA(0x0060E8D8, 0x10, void *[4], g_linkModule,
{
    (void *)FettLink_Register, (void *)FettLink_Unregister, (void *)FettLink_Startup, (void *)FettLink_Shutdown,
});

RE_VAR_DATA(0x0060E8E8, 0xc, void *[3], g_linkDebugTable,
{
    (void *)FettLink_DebugDescribe, (void *)FettLink_DebugSetFlags, (void *)FettLink_DebugGetFlags,
});

RE_VAR_DATA(0x0060EC48, 0x10, void *[4], g_debugModule,
{
    (void *)FettDebug_Register, (void *)FettDebug_Unregister, (void *)FettDebug_Startup, (void *)FettDebug_Shutdown,
});

RE_VAR_DATA(0x0060ED58, 0x10, void *[4], g_animModule,
{
    (void *)FettAnim_Register, (void *)FettAnim_Unregister, (void *)FettAnim_Startup, (void *)FettAnim_Shutdown,
});

RE_VAR_DATA(0x0060ED68, 0x4c, void *[19], g_animClass,
{
    (void *)FettAnim_Describe, (void *)FettAnim_Create, (void *)FettAnim_Destroy, (void *)FettAnim_ReadScript,
    (void *)FettAnim_WriteScript, (void *)FettAnim_Slot5, (void *)FettAnim_Slot6, (void *)FettAnim_Slot7,
    (void *)FettAnim_Refresh, (void *)FettAnim_Layout, (void *)FettAnim_Draw, (void *)FettAnim_EditText,
    (void *)FettAnim_EditProperties, (void *)FettAnim_ChooseFileDialog, (void *)FettAnim_Slot14,
    (void *)FettAnim_ResizeQuery, (void *)FettAnim_MouseEvent, (void *)FettAnim_SetValue, (void *)FettAnim_GetValue,
});

RE_VAR_DATA(0x00610BC8, 0x10, void *[4], g_scrollModule,
{
    (void *)FettScroll_Register, (void *)FettScroll_Unregister, (void *)FettScroll_Startup, (void *)FettScroll_Shutdown,
});

RE_VAR_DATA(0x00610BD8, 0x4c, void *[19], g_scrollClass,
{
    (void *)FettScroll_Describe, (void *)FettScroll_Create, (void *)FettScroll_Destroy, (void *)FettScroll_ReadScript,
    (void *)FettScroll_WriteScript, (void *)FettScroll_Slot5, (void *)FettScroll_Slot6, (void *)FettScroll_Slot7,
    (void *)FettScroll_Refresh, (void *)FettScroll_Layout, (void *)FettScroll_Draw, (void *)FettScroll_EditText,
    (void *)FettScroll_EditProperties, (void *)FettScroll_Slot13, (void *)FettScroll_Slot14,
    (void *)FettScroll_ResizeQuery, (void *)FettScroll_MouseEvent, (void *)FettScroll_SetValue,
    (void *)FettScroll_GetValue,
});

RE_VAR_DATA(0x00612FD0, 0x10, void *[4], g_mapNodeModule,
{
    (void *)FettMapNode_Register, (void *)FettMapNode_Unregister, (void *)FettMapNode_Startup,
    (void *)FettMapNode_Shutdown,
});

RE_VAR_DATA(0x00612FE0, 0x4c, void *[19], g_mapNodeClass,
{
    (void *)FettMapNode_Describe, (void *)FettMapNode_Create, (void *)FettMapNode_Destroy, (void *)FettMapNode_ReadScript,
    (void *)FettMapNode_WriteScript, (void *)FettMapNode_Slot5, (void *)FettMapNode_Slot6, (void *)FettMapNode_Slot7,
    (void *)FettMapNode_Refresh, (void *)FettMapNode_Layout, (void *)FettMapNode_Draw, (void *)FettMapNode_EditText,
    (void *)FettMapNode_EditProperties, (void *)FettMapNode_Slot13, (void *)FettMapNode_Slot14,
    (void *)FettMapNode_ResizeQuery, (void *)FettMapNode_MouseEvent, (void *)FettMapNode_SetValue,
    (void *)FettMapNode_GetValue,
});

RE_VAR_DATA(0x00613030, 0x4c, void *[19], g_navMapClass,
{
    (void *)FettNavMap_Describe, (void *)FettNavMap_Create, (void *)FettNavMap_Destroy, (void *)FettNavMap_ReadScript,
    (void *)FettNavMap_WriteScript, (void *)FettNavMap_Slot5, (void *)FettNavMap_Slot6, (void *)FettNavMap_Slot7,
    (void *)FettNavMap_Refresh, (void *)FettNavMap_Layout, (void *)FettNavMap_Draw, (void *)FettNavMap_EditText,
    (void *)FettNavMap_EditProperties, (void *)FettNavMap_ChooseFileDialog, (void *)FettNavMap_Slot14,
    (void *)FettNavMap_ResizeQuery, (void *)FettNavMap_MouseEvent, (void *)FettNavMap_SetValue,
    (void *)FettNavMap_GetValue,
});

RE_VAR_DATA(0x006141F0, 0x10, void *[4], g_radioModule,
{
    (void *)FettRadio_Register, (void *)FettRadio_Unregister, (void *)FettRadio_Startup, (void *)FettRadio_Shutdown,
});

RE_VAR_DATA(0x00614200, 0x4c, void *[19], g_radioClass,
{
    (void *)FettRadio_Describe, (void *)FettRadio_Create, (void *)FettRadio_Destroy, (void *)FettRadio_ReadScript,
    (void *)FettRadio_WriteScript, (void *)FettRadio_Slot5, (void *)FettRadio_Slot6, (void *)FettRadio_Slot7,
    (void *)FettRadio_Refresh, (void *)FettRadio_Layout, (void *)FettRadio_Draw, (void *)FettRadio_EditText,
    (void *)FettRadio_EditProperties, (void *)FettRadio_Slot13, (void *)FettRadio_Slot14, (void *)FettRadio_ResizeQuery,
    (void *)FettRadio_MouseEvent, (void *)FettRadio_SetValue, (void *)FettRadio_GetValue,
});

RE_VAR_DATA(0x00614D00, 0x10, void *[4], g_arrowModule,
{
    (void *)FettArrow_Register, (void *)FettArrow_Unregister, (void *)FettArrow_Startup, (void *)FettArrow_Shutdown,
});

RE_VAR_DATA(0x00614D10, 0x4c, void *[19], g_arrowClass,
{
    (void *)FettArrow_Describe, (void *)FettArrow_Create, (void *)FettArrow_Destroy, (void *)FettArrow_ReadScript,
    (void *)FettArrow_WriteScript, (void *)FettArrow_Slot5, (void *)FettArrow_Slot6, (void *)FettArrow_Slot7,
    (void *)FettArrow_Refresh, (void *)FettArrow_Layout, (void *)FettArrow_Draw, (void *)FettArrow_EditText,
    (void *)FettArrow_EditProperties, (void *)FettArrow_Slot13, (void *)FettArrow_Slot14, (void *)FettArrow_ResizeQuery,
    (void *)FettArrow_MouseEvent, (void *)FettArrow_SetValue, (void *)FettArrow_GetValue,
});

RE_VAR_DATA(0x00615190, 0x10, void *[4], g_fieldModule,
{
    (void *)FettField_Register, (void *)FettField_Unregister, (void *)FettField_Startup, (void *)FettField_Shutdown,
});

RE_VAR_DATA(0x006151A0, 0x4c, void *[19], g_fieldClass,
{
    (void *)FettField_Describe, (void *)FettField_Create, (void *)FettField_Destroy, (void *)FettField_ReadScript,
    (void *)FettField_WriteScript, (void *)FettField_Slot5, (void *)FettField_Slot6, (void *)FettField_Slot7,
    (void *)FettField_Refresh, (void *)FettField_Layout, (void *)FettField_Draw, (void *)FettField_EditText,
    (void *)FettField_EditProperties, (void *)FettField_Slot13, (void *)FettField_Slot14, (void *)FettField_ResizeQuery,
    (void *)FettField_MouseEvent, (void *)FettField_SetValue, (void *)FettField_GetValue,
});

RE_VAR_DATA(0x00617318, 0x10, void *[4], g_fettTextModule,
{
    (void *)FettText_Register, (void *)FettText_Unregister, (void *)FettText_Startup, (void *)FettText_Shutdown,
});

RE_VAR_DATA(0x00617328, 0x4c, void *[19], g_textClass,
{
    (void *)FettText_Describe, (void *)FettText_Create, (void *)FettText_Destroy, (void *)FettText_ReadScript,
    (void *)FettText_WriteScript, (void *)FettText_Slot5, (void *)FettText_Slot6, (void *)FettText_Slot7,
    (void *)FettText_Refresh, (void *)FettText_Layout, (void *)FettText_Draw, (void *)FettText_EditText,
    (void *)FettText_EditProperties, (void *)FettText_Slot13, (void *)FettText_Slot14, (void *)FettText_ResizeQuery,
    (void *)FettText_MouseEvent, (void *)FettText_SetValue, (void *)FettText_GetValue,
});

RE_VAR_DATA(0x00618AA0, 0x10, void *[4], g_graphicModule,
{
    (void *)FettGraphic_Register, (void *)FettGraphic_Unregister, (void *)FettGraphic_Startup,
    (void *)FettGraphic_Shutdown,
});

RE_VAR_DATA(0x00618AB0, 0x4c, void *[19], g_graphicClass,
{
    (void *)FettGraphic_Describe, (void *)FettGraphic_Create, (void *)FettGraphic_Destroy, (void *)FettGraphic_ReadScript,
    (void *)FettGraphic_WriteScript, (void *)FettGraphic_Slot5, (void *)FettGraphic_Slot6, (void *)FettGraphic_Slot7,
    (void *)FettGraphic_Refresh, (void *)FettGraphic_Layout, (void *)FettGraphic_Draw, (void *)FettGraphic_EditText,
    (void *)FettGraphic_EditProperties, (void *)FettGraphic_ChooseFileDialog, (void *)FettGraphic_Slot14,
    (void *)FettGraphic_ResizeQuery, (void *)FettGraphic_MouseEvent, (void *)FettGraphic_SetValue,
    (void *)FettGraphic_GetValue,
});
