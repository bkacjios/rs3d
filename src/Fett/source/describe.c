// Describe slots (slot 0 of every module table): the module's name, short and long description
// strings, looked up by index. Class modules (swe_*) answer 0..5 (name, short, long, ?, menu text,
// hotkey), the image readers/writers 0..2 plus 100/101 (file extensions handled).
// The strings are original .rdata; they are referenced by address.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"
#include "Libs/insane/source/image/image.h"
RE_VAR(0x006C52BC, LecShareHost *, ImgWriteAuto_host);
RE_VAR(0x006C5C08, LecShareHost *, ImgAuto_host);

#define STR(a) ((char *)(a))

// 004f2c93
char *__cdecl FettAnim_Describe(s32 what)
{
    switch (what) {
    case 0: return STR(RE_ADDR(0x0060EE74));
    case 1: return STR(RE_ADDR(0x0060EE80));
    case 2: return STR(RE_ADDR(0x0060EEAC));
    case 3: return STR(RE_ADDR(0x0060EED8));
    case 4: return STR(RE_ADDR(0x0060EEE0));
    case 5: return STR(RE_ADDR(0x0060EE70));
    default: return STR(RE_ADDR(0x00669BDC));
    }
}
RE_HOOK(0x004F2C93, FettAnim_Describe);

// 004f3b33
char *__cdecl FettScroll_Describe(s32 what)
{
    switch (what) {
    case 0: return STR(RE_ADDR(0x00610C80));
    case 1: return STR(RE_ADDR(0x00610C88));
    case 2: return STR(RE_ADDR(0x00610CB4));
    case 3: return STR(RE_ADDR(0x00610CDC));
    case 4: return STR(RE_ADDR(0x00610CE4));
    case 5: return STR(RE_ADDR(0x00610C7C));
    default: return STR(RE_ADDR(0x0066AF90));
    }
}
RE_HOOK(0x004F3B33, FettScroll_Describe);

// 004f5c77
char *__cdecl FettMapNode_Describe(s32 what)
{
    switch (what) {
    case 0: return STR(RE_ADDR(0x00613180));
    case 1: return STR(RE_ADDR(0x0061318C));
    case 2: return STR(RE_ADDR(0x006131B8));
    case 3: return STR(RE_ADDR(0x006131E4));
    case 4: return STR(RE_ADDR(0x006131EC));
    case 5: return STR(RE_ADDR(0x0061317C));
    default: return STR(RE_ADDR(0x0066C6B0));
    }
}
RE_HOOK(0x004F5C77, FettMapNode_Describe);

// 004f7665
char *__cdecl FettNavMap_Describe(s32 what)
{
    switch (what) {
    case 0: return STR(RE_ADDR(0x00613488));
    case 1: return STR(RE_ADDR(0x00613490));
    case 2: return STR(RE_ADDR(0x006134BC));
    case 3: return STR(RE_ADDR(0x006134E8));
    case 4: return STR(RE_ADDR(0x006134F0));
    case 5: return STR(RE_ADDR(0x00613484));
    default: return STR(RE_ADDR(0x0066C6B4));
    }
}
RE_HOOK(0x004F7665, FettNavMap_Describe);

// 004f9c23
char *__cdecl FettRadio_Describe(s32 what)
{
    switch (what) {
    case 0: return STR(RE_ADDR(0x006142D0));
    case 1: return STR(RE_ADDR(0x006142D8));
    case 2: return STR(RE_ADDR(0x00614300));
    case 3: return STR(RE_ADDR(0x00614328));
    case 4: return STR(RE_ADDR(0x00614330));
    case 5: return STR(RE_ADDR(0x006142CC));
    default: return STR(RE_ADDR(0x0066EDE8));
    }
}
RE_HOOK(0x004F9C23, FettRadio_Describe);

// 004faeb3
char *__cdecl FettArrow_Describe(s32 what)
{
    switch (what) {
    case 0: return STR(RE_ADDR(0x00615004));
    case 1: return STR(RE_ADDR(0x0061500C));
    case 2: return STR(RE_ADDR(0x00615034));
    case 3: return STR(RE_ADDR(0x0061505C));
    case 4: return STR(RE_ADDR(0x00615064));
    case 5: return STR(RE_ADDR(0x00615000));
    default: return STR(RE_ADDR(0x00670190));
    }
}
RE_HOOK(0x004FAEB3, FettArrow_Describe);

// 004fc043
char *__cdecl FettField_Describe(s32 what)
{
    switch (what) {
    case 0: return STR(RE_ADDR(0x00615248));
    case 1: return STR(RE_ADDR(0x00615250));
    case 2: return STR(RE_ADDR(0x00615278));
    case 3: return STR(RE_ADDR(0x006152A0));
    case 4: return STR(RE_ADDR(0x006152A8));
    case 5: return STR(RE_ADDR(0x00615244));
    default: return STR(RE_ADDR(0x0067026C));
    }
}
RE_HOOK(0x004FC043, FettField_Describe);

// 004fc653
char *__cdecl FettText_Describe(s32 what)
{
    switch (what) {
    case 0: return STR(RE_ADDR(0x006173C8));
    case 1: return STR(RE_ADDR(0x006173D0));
    case 2: return STR(RE_ADDR(0x006173F8));
    case 3: return STR(RE_ADDR(0x00617420));
    case 4: return STR(RE_ADDR(0x00617428));
    case 5: return STR(RE_ADDR(0x006173C4));
    default: return STR(RE_ADDR(0x006729B4));
    }
}
RE_HOOK(0x004FC653, FettText_Describe);

// 004ff351
char *__cdecl FettGraphic_Describe(s32 what)
{
    switch (what) {
    case 0: return STR(RE_ADDR(0x006191A4));
    case 1: return STR(RE_ADDR(0x006191AC));
    case 2: return STR(RE_ADDR(0x006191D8));
    case 3: return STR(RE_ADDR(0x00619204));
    case 4: return STR(RE_ADDR(0x0061920C));
    case 5: return STR(RE_ADDR(0x006191A0));
    default: return STR(RE_ADDR(0x006A5F74));
    }
}
RE_HOOK(0x004FF351, FettGraphic_Describe);

// 005361cb
char *__cdecl ImgWriteTga_Describe(s32 what)
{
    switch (what) {
    case 0: return STR(RE_ADDR(0x00635E3C));
    case 1: return STR(RE_ADDR(0x00635E44));
    case 2: return STR(RE_ADDR(0x00635E60));
    default: return STR(RE_ADDR(0x006C52B0));
    case 100: return STR(RE_ADDR(0x00635F14));
    }
}
RE_HOOK(0x005361CB, ImgWriteTga_Describe);

// 0053760b
char *__cdecl ImgTga_Describe(s32 what)
{
    switch (what) {
    case 0: return STR(RE_ADDR(0x006367C4));
    case 1: return STR(RE_ADDR(0x006367CC));
    case 2: return STR(RE_ADDR(0x006367E8));
    default: return STR(RE_ADDR(0x006C53BC));
    case 100: return STR(RE_ADDR(0x00636880));
    }
}
RE_HOOK(0x0053760B, ImgTga_Describe);

// 0053834b
char *__cdecl ImgBm_Describe(s32 what)
{
    switch (what) {
    case 0: return STR(RE_ADDR(0x00636A84));
    case 1: return STR(RE_ADDR(0x00636A8C));
    case 2: return STR(RE_ADDR(0x00636AA0));
    default: return STR(RE_ADDR(0x006C53D4));
    case 100: return STR(RE_ADDR(0x00636AD0));
    }
}
RE_HOOK(0x0053834B, ImgBm_Describe);

// 005393fd
char *__cdecl ImgGif_Describe(s32 what)
{
    switch (what) {
    case 0: return STR(RE_ADDR(0x00636CB0));
    case 1: return STR(RE_ADDR(0x00636CC8));
    case 2: return STR(RE_ADDR(0x00636CEC));
    default: return STR(RE_ADDR(0x006C53E8));
    case 100: return STR(RE_ADDR(0x00636DA0));
    }
}
RE_HOOK(0x005393FD, ImgGif_Describe);

// 00539e8d
char *__cdecl ImgPcx_Describe(s32 what)
{
    switch (what) {
    case 0: return STR(RE_ADDR(0x00636FFC));
    case 1: return STR(RE_ADDR(0x00637008));
    case 2: return STR(RE_ADDR(0x00637020));
    default: return STR(RE_ADDR(0x006C53FC));
    case 100: return STR(RE_ADDR(0x006370AC));
    }
}
RE_HOOK(0x00539E8D, ImgPcx_Describe);

// 0053a67d
char *__cdecl ImgFlic_Describe(s32 what)
{
    switch (what) {
    case 0: return STR(RE_ADDR(0x0063732C));
    case 1: return STR(RE_ADDR(0x00637344));
    case 2: return STR(RE_ADDR(0x00637368));
    default: return STR(RE_ADDR(0x006C5410));
    case 100: return STR(RE_ADDR(0x006373C4));
    case 0x65: return STR(RE_ADDR(0x006373CC));
    }
}
RE_HOOK(0x0053A67D, ImgFlic_Describe);

// 0053bc0d
char *__cdecl ImgIlbm_Describe(s32 what)
{
    switch (what) {
    case 0: return STR(RE_ADDR(0x00637648));
    case 1: return STR(RE_ADDR(0x00637658));
    case 2: return STR(RE_ADDR(0x00637698));
    default: return STR(RE_ADDR(0x006C5BFC));
    case 100: return STR(RE_ADDR(0x006377C8));
    }
}
RE_HOOK(0x0053BC0D, ImgIlbm_Describe);

// ---- image dispatchers: slot 100..119 asks the chained modules in turn ---------------------------
// The dispatcher answers 0..2 itself. For 100 + k it walks every other module of its class (the
// ones published as "<CLASS>.chainto"), asking each for 100, 101, ... until the k-th non-empty
// answer (the file extensions) is reached.
typedef char *(__cdecl * DescribeFn)(s32 what);

static char *imgChainDescribe(LecShareHost *host, const char *className, const char *chainName, void *self,
                              s32 what, char *fallback)
{
    char *text = 0;
    s32 count = host->Exists(className);
    for (s32 i = 0; i < count && what >= 100; i++) {
        const char *name = host->Enumerate(className, i);
        if (name == 0)
            continue;
        DescribeFn *tbl = (DescribeFn *)host->Acquire(chainName, name);
        if (tbl == 0)
            continue;
        if ((void *)tbl != self) {
            s32 k = 0;
            do {
                text = tbl[0](k + 100);
                k++;
                if (text != 0 && text[0] != 0)
                    what--;
            } while (text != 0 && text[0] != 0 && what >= 100);
        }
        host->Release(tbl);
    }
    return (what < 100) ? text : fallback;
}

// 0053693d
char *__cdecl ImgWriteAuto_Describe(s32 what)
{
    switch (what) {
    case 0: return STR(RE_ADDR(0x00636158));
    case 1: return STR(RE_ADDR(0x00636164));
    case 2: return STR(RE_ADDR(0x006361A4));
    default: break;
    }
    if (what < 100 || what >= 120)
        return STR(RE_ADDR(0x006C52C4));
    return imgChainDescribe(ImgWriteAuto_host, STR(RE_ADDR(0x0063628C)), STR(RE_ADDR(0x006362A4)),
                            g_imgWriteAutoTable, what, STR(RE_ADDR(0x006C52C4)));
}
RE_HOOK(0x0053693D, ImgWriteAuto_Describe);

// 0053caad
char *__cdecl ImgAuto_Describe(s32 what)
{
    switch (what) {
    case 0: return STR(RE_ADDR(0x00637A14));
    case 1: return STR(RE_ADDR(0x00637A20));
    case 2: return STR(RE_ADDR(0x00637A60));
    default: break;
    }
    if (what < 100 || what >= 120)
        return STR(RE_ADDR(0x006C5C10));
    return imgChainDescribe(ImgAuto_host, STR(RE_ADDR(0x00637B80)), STR(RE_ADDR(0x00637B98)),
                            g_imgAutoTable, what, STR(RE_ADDR(0x006C5C10)));
}
RE_HOOK(0x0053CAAD, ImgAuto_Describe);
