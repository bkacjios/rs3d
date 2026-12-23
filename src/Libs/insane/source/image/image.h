// The tables of the image readers and writers: g_img*Module is the LECMODULE table (register, unregister, startup,
// shutdown), g_img*Table the READANIM (ImgReadVtbl) or WRITEANIM (ImgWriteVtbl) service. Each is defined in the module's
// source file; the Register functions publish them.
#pragma once
#include "Libs/insane/source/insane.h"

RE_VAR(0x00635CD8, void *[4], g_imgWriteTgaModule);
RE_VAR(0x00635CE8, void *[9], g_imgWriteTgaTable);
RE_VAR(0x00636038, void *[4], g_imgWriteAutoModule);
RE_VAR(0x00636048, void *[9], g_imgWriteAutoTable);
RE_VAR(0x00636678, void *[4], g_imgTgaModule);
RE_VAR(0x00636688, void *[7], g_imgTgaTable);
RE_VAR(0x00636940, void *[4], g_imgBmModule);
RE_VAR(0x00636950, void *[7], g_imgBmTable);
RE_VAR(0x00636B80, void *[4], g_imgGifModule);
RE_VAR(0x00636B90, void *[7], g_imgGifTable);
RE_VAR(0x00636EF0, void *[4], g_imgPcxModule);
RE_VAR(0x00636F00, void *[7], g_imgPcxTable);
RE_VAR(0x00637218, void *[4], g_imgFlicModule);
RE_VAR(0x00637228, void *[7], g_imgFlicTable);
RE_VAR(0x00637528, void *[4], g_imgIlbmModule);
RE_VAR(0x00637538, void *[7], g_imgIlbmTable);
RE_VAR(0x00637900, void *[4], g_imgAutoModule);
RE_VAR(0x00637910, void *[7], g_imgAutoTable);

s32 __cdecl ImgWriteTga_Register(LecShareHost *host, void *param);
void __cdecl ImgWriteTga_Unregister(void);
char *__cdecl ImgWriteTga_Describe(s32 what);
s32 __cdecl ImgWriteAuto_Register(LecShareHost *host, void *param);
void __cdecl ImgWriteAuto_Unregister(void);
char *__cdecl ImgWriteAuto_Describe(s32 what);
s32 __cdecl ImgTga_Register(LecShareHost *host, void *param);
void __cdecl ImgTga_Unregister(void);
char *__cdecl ImgTga_Describe(s32 what);
s32 __cdecl ImgBm_Register(LecShareHost *host, void *param);
void __cdecl ImgBm_Unregister(void);
char *__cdecl ImgBm_Describe(s32 what);
s32 __cdecl ImgGif_Register(LecShareHost *host, void *param);
void __cdecl ImgGif_Unregister(void);
char *__cdecl ImgGif_Describe(s32 what);
s32 __cdecl ImgPcx_Register(LecShareHost *host, void *param);
void __cdecl ImgPcx_Unregister(void);
char *__cdecl ImgPcx_Describe(s32 what);
s32 __cdecl ImgFlic_Register(LecShareHost *host, void *param);
void __cdecl ImgFlic_Unregister(void);
char *__cdecl ImgFlic_Describe(s32 what);
s32 __cdecl ImgIlbm_Register(LecShareHost *host, void *param);
void __cdecl ImgIlbm_Unregister(void);
char *__cdecl ImgIlbm_Describe(s32 what);
s32 __cdecl ImgAuto_Register(LecShareHost *host, void *param);
void __cdecl ImgAuto_Unregister(void);
char *__cdecl ImgAuto_Describe(s32 what);
s32 __cdecl ImgWriteTga_Setup(void *handle);
s32 __cdecl ImgWriteTga_Slot7(void);
s32 __cdecl ImgWriteTga_Slot8(void);
s32 __cdecl ImgPcx_Accepts(const char *name, s32 pass);  // Readauto.c
s32 __cdecl ImgWriteAuto_Accepts(const char *name, s32 pass);
