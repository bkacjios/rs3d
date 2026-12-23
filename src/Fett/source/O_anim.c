// Fett/source/O_anim.c (assert path): the ANIM class (0x41c byte objects): Create and Destroy.
// Class data: FettAnim (O_anim.h).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"
#include "O_anim.h"

RE_FUNC(0x004F39CC, void, __cdecl, FettAnim_Fn4f39cc, (void));
RE_VAR(0x00708610, void* *, g_animSvc_d);  // slot 5 (+0x14) releases a handle

// 004f2cf8
s32 __cdecl FettAnim_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, sizeof(FettAnim), RE_ADDR(0x0060EEEC), 0xb0);
    if (r != 0)
        return r;
    FettAnim *self = (FettAnim *)*out;
    self->frameRate = 0xc;
    self->spoolSize = 0x7d000;
    self->maxFrameSize = 0x7d000;
    return 0;
}
RE_HOOK(0x004F2CF8, FettAnim_Create);

// 004f2d80: stops the animation module first (the original reads *obj before testing obj).
void __cdecl FettAnim_Destroy(FettObject **obj)
{
    FettAnim *self = (FettAnim *)*obj;
    FettAnim_Fn4f39cc();
    if (obj == 0) {
        Insane_ErrorPrintf(STR(RE_ADDR(0x0060EF3C)), STR(RE_ADDR(0x0060EF14)), 0xd7);
    } else if (self == 0) {
        Insane_ErrorPrintf(STR(RE_ADDR(0x0060EF84)), STR(RE_ADDR(0x0060EF5C)), 0xd8);
    } else {
        if (self->player != 0)
            ((void(__cdecl *)(void *))g_animSvc_d[0x14 / 4])(&self->player);
        if (*obj != 0)
            g_fettMem->Free(*obj, STR(RE_ADDR(0x0060EFA4)), 0xe2);
        *obj = 0;
    }
}
RE_HOOK(0x004F2D80, FettAnim_Destroy);

#define g_animScriptLine RE_ARRAY(0x00669B08, char)

// 004f2e21: "%lx %d %d" (options, frameRate, unk_3f4), "%ld %ld %d %d %d" (maxFrameSize, spoolSize, shiftX, shiftY, playOnce),
// two skipped lines, then chosenDir and chosenFile, which are copied to `dir` and `file`.
s32 __cdecl FettAnim_ReadScript(void *file, FettObject *obj)
{
    FettAnim *self = (FettAnim *)obj;
    g_fettFile->Gets(file, g_animScriptLine, 0xc7);
    g_fettFile->Gets(file, g_animScriptLine, 0xc7);
    Crt_Sscanf(g_animScriptLine, "%lx %d %d", &self->options, &self->frameRate, &self->unk_3f4);
    g_fettFile->Gets(file, g_animScriptLine, 0x4f);
    Crt_Sscanf(g_animScriptLine, "%ld %ld %d %d %d", &self->maxFrameSize, &self->spoolSize, &self->shiftX,
               &self->shiftY, &self->playOnce);
    g_fettFile->Gets(file, g_animScriptLine, 0x4f);
    g_fettFile->Gets(file, g_animScriptLine, 0x4f);
    FettDb_ReadRecordRef(self->chosenDir, FettSkipTokens(g_animScriptLine, 0));
    g_fettFile->Gets(file, g_animScriptLine, 0x4f);
    FettDb_ReadRecordRef(self->chosenFile, FettSkipTokens(g_animScriptLine, 0));
    Crt_Strcpy(self->dir, self->chosenDir);
    Crt_Strcpy(self->file, self->chosenFile);
    return 0;
}
RE_HOOK(0x004F2E21, FettAnim_ReadScript);

// 004f2fab
s32 __cdecl FettAnim_WriteScript(void *file, FettObject *obj, s32 indent)
{
    FettAnim *self = (FettAnim *)obj;
    char pad[80];
    FettClassIndent(pad, indent, STR(RE_ADDR(0x0060EFEC)));
    g_fettFile->Printf(file, "%sANIM\n", pad);
    g_fettFile->Printf(file, "%s   %lx %d %d\n", pad, self->options, self->frameRate, self->unk_3f4);
    g_fettFile->Printf(file, "%s   %ld %ld %d %d %d\n", pad, self->maxFrameSize, self->spoolSize, self->shiftX,
                       self->shiftY, self->playOnce);
    g_fettFile->Printf(file, "%s   \n", pad);
    g_fettFile->Printf(file, "%s   %s\n", pad, self->chosenDir);
    g_fettFile->Printf(file, "%s   %s\n", pad, self->chosenFile);
    return 0;
}
RE_HOOK(0x004F2FAB, FettAnim_WriteScript);
