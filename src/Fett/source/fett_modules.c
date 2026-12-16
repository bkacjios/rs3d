// Fett/source/*: LECMODULE register / unregister entry points of the shell modules (swe_<class>,
// their debug interfaces, services). Each Register stores the LecShare host and its config string
// and publishes the module's tables; Unregister withdraws them again.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
//
// The names and vtables published here are original .rdata (the tables point at the original
// functions, which the hooks patch in place), so they are referenced by address.
#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"

#define NAME(a) ((char *)(a))
#define TABLE(a) ((void *)(a))

// 004ec790
s32 __cdecl FettObject_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x6596e4, LecShareHost *) = host;
    RE_GLOBAL(0x659838, void *) = param;
    RE_GLOBAL(0x6596e4, LecShareHost *)->Publish(NAME(RE_ADDR(0x0060E314)), TABLE(RE_ADDR(0x0060E298)));
    return 0;
}
RE_HOOK(0x004EC790, FettObject_Register);

// 004f1370
s32 __cdecl FettLink_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x6599e0, LecShareHost *) = host;
    RE_GLOBAL(0x6599f8, void *) = param;
    RE_GLOBAL(0x6599e0, LecShareHost *)->Publish(NAME(RE_ADDR(0x0060E8FC)), TABLE(RE_ADDR(0x0060E8D8)));
    RE_GLOBAL(0x6599e0, LecShareHost *)->Publish(NAME(RE_ADDR(0x0060E910)), TABLE(RE_ADDR(0x006599B0)));
    RE_GLOBAL(0x6599e0, LecShareHost *)->Publish(NAME(RE_ADDR(0x0060E928)), TABLE(RE_ADDR(0x0060E8E8)));
    return 0;
}
RE_HOOK(0x004F1370, FettLink_Register);

// 004f26b0
s32 __cdecl FettDebug_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x669a34, LecShareHost *) = host;
    RE_GLOBAL(0x669ae0, void *) = param;
    RE_GLOBAL(0x669a34, LecShareHost *)->Publish(NAME(RE_ADDR(0x0060EC58)), TABLE(RE_ADDR(0x0060EC48)));
    return 0;
}
RE_HOOK(0x004F26B0, FettDebug_Register);

// 004f2c20
s32 __cdecl FettAnim_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x669b00, LecShareHost *) = host;
    RE_GLOBAL(0x669bd0, void *) = param;
    RE_GLOBAL(0x669b00, LecShareHost *)->Publish(NAME(RE_ADDR(0x0060EE28)), TABLE(RE_ADDR(0x0060ED58)));
    RE_GLOBAL(0x669b00, LecShareHost *)->Publish(NAME(RE_ADDR(0x0060EE3C)), TABLE(RE_ADDR(0x0060ED68)));
    return 0;
}
RE_HOOK(0x004F2C20, FettAnim_Register);

// 004f3ac0
s32 __cdecl FettScroll_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x66af68, LecShareHost *) = host;
    RE_GLOBAL(0x66af6c, void *) = param;
    RE_GLOBAL(0x66af68, LecShareHost *)->Publish(NAME(RE_ADDR(0x00610C24)), TABLE(RE_ADDR(0x00610BC8)));
    RE_GLOBAL(0x66af68, LecShareHost *)->Publish(NAME(RE_ADDR(0x00610C3C)), TABLE(RE_ADDR(0x00610BD8)));
    return 0;
}
RE_HOOK(0x004F3AC0, FettScroll_Register);

// 004f5bb0
s32 __cdecl FettMapNode_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x66c544, LecShareHost *) = host;
    RE_GLOBAL(0x66c548, void *) = param;
    RE_GLOBAL(0x66c544, LecShareHost *)->Publish(NAME(RE_ADDR(0x006130EC)), TABLE(RE_ADDR(0x00612FD0)));
    RE_GLOBAL(0x66c544, LecShareHost *)->Publish(NAME(RE_ADDR(0x00613104)), TABLE(RE_ADDR(0x00612FE0)));
    RE_GLOBAL(0x66c544, LecShareHost *)->Publish(NAME(RE_ADDR(0x0061311C)), TABLE(RE_ADDR(0x00613030)));
    return 0;
}
RE_HOOK(0x004F5BB0, FettMapNode_Register);

// 004f9bb0
s32 __cdecl FettRadio_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x66c6b8, LecShareHost *) = host;
    RE_GLOBAL(0x66edd0, void *) = param;
    RE_GLOBAL(0x66c6b8, LecShareHost *)->Publish(NAME(RE_ADDR(0x00614284)), TABLE(RE_ADDR(0x006141F0)));
    RE_GLOBAL(0x66c6b8, LecShareHost *)->Publish(NAME(RE_ADDR(0x00614298)), TABLE(RE_ADDR(0x00614200)));
    return 0;
}
RE_HOOK(0x004F9BB0, FettRadio_Register);

// 004fae40
s32 __cdecl FettArrow_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x66edf0, LecShareHost *) = host;
    RE_GLOBAL(0x670184, void *) = param;
    RE_GLOBAL(0x66edf0, LecShareHost *)->Publish(NAME(RE_ADDR(0x00614FB8)), TABLE(RE_ADDR(0x00614D00)));
    RE_GLOBAL(0x66edf0, LecShareHost *)->Publish(NAME(RE_ADDR(0x00614FCC)), TABLE(RE_ADDR(0x00614D10)));
    return 0;
}
RE_HOOK(0x004FAE40, FettArrow_Register);

// 004fbfd0
s32 __cdecl FettField_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x670198, LecShareHost *) = host;
    RE_GLOBAL(0x670268, void *) = param;
    RE_GLOBAL(0x670198, LecShareHost *)->Publish(NAME(RE_ADDR(0x006151EC)), TABLE(RE_ADDR(0x00615190)));
    RE_GLOBAL(0x670198, LecShareHost *)->Publish(NAME(RE_ADDR(0x00615204)), TABLE(RE_ADDR(0x006151A0)));
    return 0;
}
RE_HOOK(0x004FBFD0, FettField_Register);

// 004fc5e0
s32 __cdecl FettText_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x672988, LecShareHost *) = host;
    RE_GLOBAL(0x672990, void *) = param;
    RE_GLOBAL(0x672988, LecShareHost *)->Publish(NAME(RE_ADDR(0x0061737C)), TABLE(RE_ADDR(0x00617318)));
    RE_GLOBAL(0x672988, LecShareHost *)->Publish(NAME(RE_ADDR(0x00617390)), TABLE(RE_ADDR(0x00617328)));
    return 0;
}
RE_HOOK(0x004FC5E0, FettText_Register);

// 004ff1f0
s32 __cdecl FettGraphic_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x6729c8, LecShareHost *) = host;
    RE_GLOBAL(0x6a5e4c, void *) = param;
    RE_GLOBAL(0x6729c8, LecShareHost *)->Publish(NAME(RE_ADDR(0x00619140)), TABLE(RE_ADDR(0x00618AA0)));
    RE_GLOBAL(0x6729c8, LecShareHost *)->Publish(NAME(RE_ADDR(0x00619158)), TABLE(RE_ADDR(0x00618AB0)));
    return 0;
}
RE_HOOK(0x004FF1F0, FettGraphic_Register);

// 00536070
s32 __cdecl ImgWriteTga_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x6c52a8, LecShareHost *) = host;
    RE_GLOBAL(0x6c52ac, void *) = param;
    RE_GLOBAL(0x6c52a8, LecShareHost *)->Publish(NAME(RE_ADDR(0x00635D0C)), TABLE(RE_ADDR(0x00635CD8)));
    RE_GLOBAL(0x6c52a8, LecShareHost *)->Publish(NAME(RE_ADDR(0x00635D28)), TABLE(RE_ADDR(0x00635CE8)));
    return 0;
}
RE_HOOK(0x00536070, ImgWriteTga_Register);

// 00536830
s32 __cdecl ImgWriteAuto_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x6c52bc, LecShareHost *) = host;
    RE_GLOBAL(0x6c52c0, void *) = param;
    RE_GLOBAL(0x6c52bc, LecShareHost *)->Publish(NAME(RE_ADDR(0x0063606C)), TABLE(RE_ADDR(0x00636038)));
    RE_GLOBAL(0x6c52bc, LecShareHost *)->Publish(NAME(RE_ADDR(0x00636088)), TABLE(RE_ADDR(0x00636048)));
    return 0;
}
RE_HOOK(0x00536830, ImgWriteAuto_Register);

// 005374b0
s32 __cdecl ImgTga_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x6c53b4, LecShareHost *) = host;
    RE_GLOBAL(0x6c53b8, void *) = param;
    RE_GLOBAL(0x6c53b4, LecShareHost *)->Publish(NAME(RE_ADDR(0x006366A4)), TABLE(RE_ADDR(0x00636678)));
    RE_GLOBAL(0x6c53b4, LecShareHost *)->Publish(NAME(RE_ADDR(0x006366C0)), TABLE(RE_ADDR(0x00636688)));
    return 0;
}
RE_HOOK(0x005374B0, ImgTga_Register);

// 005381f0
s32 __cdecl ImgBm_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x6c53cc, LecShareHost *) = host;
    RE_GLOBAL(0x6c53d0, void *) = param;
    RE_GLOBAL(0x6c53cc, LecShareHost *)->Publish(NAME(RE_ADDR(0x0063696C)), TABLE(RE_ADDR(0x00636940)));
    RE_GLOBAL(0x6c53cc, LecShareHost *)->Publish(NAME(RE_ADDR(0x00636984)), TABLE(RE_ADDR(0x00636950)));
    return 0;
}
RE_HOOK(0x005381F0, ImgBm_Register);

// 005392f0
s32 __cdecl ImgGif_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x6c53e0, LecShareHost *) = host;
    RE_GLOBAL(0x6c53e4, void *) = param;
    RE_GLOBAL(0x6c53e0, LecShareHost *)->Publish(NAME(RE_ADDR(0x00636BD0)), TABLE(RE_ADDR(0x00636B80)));
    RE_GLOBAL(0x6c53e0, LecShareHost *)->Publish(NAME(RE_ADDR(0x00636BEC)), TABLE(RE_ADDR(0x00636B90)));
    return 0;
}
RE_HOOK(0x005392F0, ImgGif_Register);

// 00539d80
s32 __cdecl ImgPcx_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x6c53f4, LecShareHost *) = host;
    RE_GLOBAL(0x6c53f8, void *) = param;
    RE_GLOBAL(0x6c53f4, LecShareHost *)->Publish(NAME(RE_ADDR(0x00636F1C)), TABLE(RE_ADDR(0x00636EF0)));
    RE_GLOBAL(0x6c53f4, LecShareHost *)->Publish(NAME(RE_ADDR(0x00636F38)), TABLE(RE_ADDR(0x00636F00)));
    return 0;
}
RE_HOOK(0x00539D80, ImgPcx_Register);

// 0053a570
s32 __cdecl ImgFlic_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x6c5408, LecShareHost *) = host;
    RE_GLOBAL(0x6c540c, void *) = param;
    RE_GLOBAL(0x6c5408, LecShareHost *)->Publish(NAME(RE_ADDR(0x00637244)), TABLE(RE_ADDR(0x00637218)));
    RE_GLOBAL(0x6c5408, LecShareHost *)->Publish(NAME(RE_ADDR(0x00637260)), TABLE(RE_ADDR(0x00637228)));
    return 0;
}
RE_HOOK(0x0053A570, ImgFlic_Register);

// 0053bb00
s32 __cdecl ImgIlbm_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x6c5420, LecShareHost *) = host;
    RE_GLOBAL(0x6c5bf8, void *) = param;
    RE_GLOBAL(0x6c5420, LecShareHost *)->Publish(NAME(RE_ADDR(0x00637560)), TABLE(RE_ADDR(0x00637528)));
    RE_GLOBAL(0x6c5420, LecShareHost *)->Publish(NAME(RE_ADDR(0x0063757C)), TABLE(RE_ADDR(0x00637538)));
    return 0;
}
RE_HOOK(0x0053BB00, ImgIlbm_Register);

// 0053c9a0
s32 __cdecl ImgAuto_Register(LecShareHost *host, void *param)
{
    RE_GLOBAL(0x6c5c08, LecShareHost *) = host;
    RE_GLOBAL(0x6c5c0c, void *) = param;
    RE_GLOBAL(0x6c5c08, LecShareHost *)->Publish(NAME(RE_ADDR(0x0063792C)), TABLE(RE_ADDR(0x00637900)));
    RE_GLOBAL(0x6c5c08, LecShareHost *)->Publish(NAME(RE_ADDR(0x00637948)), TABLE(RE_ADDR(0x00637910)));
    return 0;
}
RE_HOOK(0x0053C9A0, ImgAuto_Register);

// 004f13c6
void __cdecl FettLink_Unregister(void)
{
    RE_GLOBAL(0x6599e0, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x0060E940)));
    RE_GLOBAL(0x6599e0, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x0060E958)));
    RE_GLOBAL(0x6599e0, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x0060E96C)));
}
RE_HOOK(0x004F13C6, FettLink_Unregister);

// 004f2c61
void __cdecl FettAnim_Unregister(void)
{
    RE_GLOBAL(0x669b00, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x0060EE4C)));
    RE_GLOBAL(0x669b00, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x0060EE5C)));
}
RE_HOOK(0x004F2C61, FettAnim_Unregister);

// 004f3b01
void __cdecl FettScroll_Unregister(void)
{
    RE_GLOBAL(0x66af68, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00610C50)));
    RE_GLOBAL(0x66af68, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00610C64)));
}
RE_HOOK(0x004F3B01, FettScroll_Unregister);

// 004f5c06
void __cdecl FettMapNode_Unregister(void)
{
    RE_GLOBAL(0x66c544, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00613134)));
    RE_GLOBAL(0x66c544, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x0061314C)));
    RE_GLOBAL(0x66c544, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00613164)));
}
RE_HOOK(0x004F5C06, FettMapNode_Unregister);

// 004f9bf1
void __cdecl FettRadio_Unregister(void)
{
    RE_GLOBAL(0x66c6b8, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x006142A8)));
    RE_GLOBAL(0x66c6b8, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x006142B8)));
}
RE_HOOK(0x004F9BF1, FettRadio_Unregister);

// 004fae81
void __cdecl FettArrow_Unregister(void)
{
    RE_GLOBAL(0x66edf0, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00614FDC)));
    RE_GLOBAL(0x66edf0, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00614FEC)));
}
RE_HOOK(0x004FAE81, FettArrow_Unregister);

// 004fc011
void __cdecl FettField_Unregister(void)
{
    RE_GLOBAL(0x670198, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00615218)));
    RE_GLOBAL(0x670198, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x0061522C)));
}
RE_HOOK(0x004FC011, FettField_Unregister);

// 004fc621
void __cdecl FettText_Unregister(void)
{
    RE_GLOBAL(0x672988, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x006173A0)));
    RE_GLOBAL(0x672988, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x006173B0)));
}
RE_HOOK(0x004FC621, FettText_Unregister);

// 004ff231
void __cdecl FettGraphic_Unregister(void)
{
    RE_GLOBAL(0x6729c8, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x0061916C)));
    RE_GLOBAL(0x6729c8, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00619180)));
}
RE_HOOK(0x004FF231, FettGraphic_Unregister);

// 005360b1
void __cdecl ImgWriteTga_Unregister(void)
{
    RE_GLOBAL(0x6c52a8, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00635D40)));
    RE_GLOBAL(0x6c52a8, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00635D58)));
}
RE_HOOK(0x005360B1, ImgWriteTga_Unregister);

// 00536871
void __cdecl ImgWriteAuto_Unregister(void)
{
    RE_GLOBAL(0x6c52bc, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x006360A0)));
    RE_GLOBAL(0x6c52bc, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x006360B8)));
}
RE_HOOK(0x00536871, ImgWriteAuto_Unregister);

// 005374f1
void __cdecl ImgTga_Unregister(void)
{
    RE_GLOBAL(0x6c53b4, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x006366D4)));
    RE_GLOBAL(0x6c53b4, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x006366E8)));
}
RE_HOOK(0x005374F1, ImgTga_Unregister);

// 00538231
void __cdecl ImgBm_Unregister(void)
{
    RE_GLOBAL(0x6c53cc, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00636998)));
    RE_GLOBAL(0x6c53cc, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x006369AC)));
}
RE_HOOK(0x00538231, ImgBm_Unregister);

// 00539331
void __cdecl ImgGif_Unregister(void)
{
    RE_GLOBAL(0x6c53e0, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00636C00)));
    RE_GLOBAL(0x6c53e0, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00636C14)));
}
RE_HOOK(0x00539331, ImgGif_Unregister);

// 00539dc1
void __cdecl ImgPcx_Unregister(void)
{
    RE_GLOBAL(0x6c53f4, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00636F4C)));
    RE_GLOBAL(0x6c53f4, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00636F60)));
}
RE_HOOK(0x00539DC1, ImgPcx_Unregister);

// 0053a5b1
void __cdecl ImgFlic_Unregister(void)
{
    RE_GLOBAL(0x6c5408, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00637278)));
    RE_GLOBAL(0x6c5408, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00637290)));
}
RE_HOOK(0x0053A5B1, ImgFlic_Unregister);

// 0053bb41
void __cdecl ImgIlbm_Unregister(void)
{
    RE_GLOBAL(0x6c5420, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00637594)));
    RE_GLOBAL(0x6c5420, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x006375AC)));
}
RE_HOOK(0x0053BB41, ImgIlbm_Unregister);

// 0053c9e1
void __cdecl ImgAuto_Unregister(void)
{
    RE_GLOBAL(0x6c5c08, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00637960)));
    RE_GLOBAL(0x6c5c08, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x00637978)));
}
RE_HOOK(0x0053C9E1, ImgAuto_Unregister);

// 00556777
void __cdecl Gui_Unregister(void)
{
    RE_GLOBAL(0x72b560, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x0063A50C)));
    RE_GLOBAL(0x72b560, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x0063A51C)));
    RE_GLOBAL(0x72b560, LecShareHost *)->Unpublish(NAME(RE_ADDR(0x0063A528)));
}
RE_HOOK(0x00556777, Gui_Unregister);
