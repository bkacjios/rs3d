// Fett/source/O_radio.c (assert path): the RADIO class (0x2e0 byte objects): Create, Destroy and the
// script text reader/writer. Class data: +0x1e0 "On" label, +0x1f5 "Off" label, +0x20c malloc'd text
// block (TSTART..TEND in the script), +0x210/+0x214 the "%ld %lx" line, +0x220 = 1, +0x224 = -1,
// +0x228 value.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

#define g_radioScriptLine RE_ARRAY(0x0066DA48, char)
#define g_radioWord RE_ARRAY(0x0066C6C0, char)
#define RADIO_FILE "D:\\Scoundrel\\Code\\Fett\\source\\O_radio.c"

// 004f9c88
s32 __cdecl FettRadio_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, 0x2e0, 0x00614338, 0xb4);
    if (r != 0)
        return r;
    FettObject *o = *out;
    FIELD(o, 0x214) = RE_GLOBAL(0x0061424C, s32);
    FIELD(o, 0x218) = RE_GLOBAL(0x00614250, s32);
    FIELD(o, 0x224) = -1;
    FIELD(o, 0x220) = 1;
    Crt_Strcpy(FCHARS(o, 0x1e0), "On");
    Crt_Strcpy(FCHARS(o, 0x1f5), "Off");
    return 0;
}
RE_HOOK(0x004F9C88, FettRadio_Create);

// 004f9d51
void __cdecl FettRadio_Destroy(FettObject **obj)
{
    FettObject *o = *obj;
    if (obj == 0) {
        Insane_ErrorPrintf("%s line %d: Free Null handle.", RADIO_FILE, 0xd2);
    } else if (o == 0) {
        Insane_ErrorPrintf("%s line %d: Free Null object.", RADIO_FILE, 0xd3);
    } else {
        if (FIELD(o, 0x20c) != 0) {
            if (FIELD(o, 0x20c) != 0)
                g_fettMem->Free((void *)FIELD(o, 0x20c), RADIO_FILE, 0xd5);
            FIELD(o, 0x20c) = 0;
        }
        if (*obj != 0)
            g_fettMem->Free(*obj, RADIO_FILE, 0xd7);
        *obj = 0;
    }
}
RE_HOOK(0x004F9D51, FettRadio_Destroy);

// Reads one text line, then the first word of it: 1 while the line is not "TEND".
static s32 radioLineIsText(void *file)
{
    if (g_fettFile->Gets(file, g_radioScriptLine, 0x1387) == 0)
        return 0;
    g_radioWord[0] = 0;
    Crt_Sscanf(g_radioScriptLine, " %s", g_radioWord);
    return strcmp("TEND", g_radioWord) != 0;
}

// 004f9e13: after the header lines the text up to "TEND" is read twice: once to size the buffer (the
// file position is saved with FILE slot 4 and restored with slot 5), once to concatenate the lines.
s32 __cdecl FettRadio_ReadScript(void *file, FettObject *obj)
{
    if (FIELD(obj, 0x20c) != 0) {
        if (FIELD(obj, 0x20c) != 0)
            g_fettMem->Free((void *)FIELD(obj, 0x20c), RADIO_FILE, 0xed);
        FIELD(obj, 0x20c) = 0;
    }
    g_fettFile->Gets(file, g_radioScriptLine, 0xc7);
    Crt_Sscanf(g_radioScriptLine, "%ld %lx", FPTR(obj, 0x210), FPTR(obj, 0x214));
    g_fettFile->Gets(file, g_radioScriptLine, 0x4f);
    FettDb_ReadRecordRef(FCHARS(obj, 0x1e0), FettSkipTokens(g_radioScriptLine, 0));
    g_fettFile->Gets(file, g_radioScriptLine, 0x4f);
    FettDb_ReadRecordRef(FCHARS(obj, 0x1f5), FettSkipTokens(g_radioScriptLine, 0));
    g_fettFile->Gets(file, g_radioScriptLine, 0x4f);
    g_fettFile->Gets(file, g_radioScriptLine, 0x4f);
    g_fettFile->Gets(file, g_radioScriptLine, 0xc7);
    s32 total = 0;
    s32 pos = g_fettFile->Tell(file);
    while (radioLineIsText(file))
        total += strlen(g_radioScriptLine);
    FIELD(obj, 0x20c) = (s32)g_fettMem->Alloc(total + 1, RADIO_FILE, 0x115);
    if (FIELD(obj, 0x20c) == 0) {
        g_fettFile->Gets(file, g_radioScriptLine, 0x4f);
        Insane_ErrorPrintf("Can't allocate memory for radio text buffer");
        return -1;
    }
    g_fettFile->Seek(file, pos, 0);
    char *text = (char *)FIELD(obj, 0x20c);
    text[0] = 0;
    while (radioLineIsText(file))
        Crt_Strcat(text, g_radioScriptLine);
    return 0;
}
RE_HOOK(0x004F9E13, FettRadio_ReadScript);

// 004fa0dd
s32 __cdecl FettRadio_WriteScript(void *file, FettObject *obj, s32 indent)
{
    char pad[80];
    FettClassIndent(pad, indent, STR(0x006144DC));
    g_fettFile->Printf(file, "%s   %ld %lx\n", pad, FIELD(obj, 0x210), FIELD(obj, 0x214));
    g_fettFile->Printf(file, "%s   %s\n", pad, FCHARS(obj, 0x1e0));
    g_fettFile->Printf(file, "%s   %s\n", pad, FCHARS(obj, 0x1f5));
    g_fettFile->Printf(file, "%s   \n", pad);
    g_fettFile->Printf(file, "%s   \n", pad);
    g_fettFile->Printf(file, "%s   TSTART\n", pad);
    if (FIELD(obj, 0x20c) != 0) {
        char *text = (char *)FIELD(obj, 0x20c);
        s32 len = strlen(text);
        if (len != 0) {
            g_fettFile->Write(file, text, len);
            if (strcmp(text + len - strlen("\n"), "\n") != 0)
                g_fettFile->Printf(file, "\n");
        }
    }
    g_fettFile->Printf(file, "%s   TEND\n", pad);
    return 0;
}
RE_HOOK(0x004FA0DD, FettRadio_WriteScript);

// 004fa683: RADIO draw: the shade and editor frame, then one line per entry: the caption (+0x1e0 when the line is
// the selected one +0x228, else +0x1f5) at the left and the entry's own text (a slice of +0x20c, temporarily
// terminated in place) after the caption column (+0x230). Line height +0x22c, entry count +0x234.
// The original hands its own rectangle (uninitialised when clip was null) to the text drawing: the C version
// always computes the rectangle and intersects only when a clip is given.
s32 __cdecl FettRadio_Draw(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b)
{
    InsaneRect vis;
    vis.x = obj->rect.x - obj->unk_068 - obj->unk_064;
    vis.y = obj->rect.y - obj->unk_068 - obj->unk_064;
    vis.w = obj->rect.w + (obj->unk_068 + obj->unk_064) * 2;
    vis.h = obj->rect.h + (obj->unk_068 + obj->unk_064) * 2;
    if (clip != 0) {
        s32 r = Fett_RectIntersect(&vis, &vis, clip);
        if (r != 0)
            return r;
    }
    Fett_DrawShade(obj, dst, &vis, obj->rect.x, obj->rect.y, obj->rect.w, obj->rect.h, obj->unk_074 >> 24);
    Fett_DrawEditorFrame(obj, dst, &vis, obj->rect.x, obj->rect.y, obj->rect.w, obj->rect.h, obj->unk_06c >> 24);
    for (s32 i = 0; i < FIELD(obj, 0x234); i++) {
        s32 lineY = obj->rect.y + i * FIELD(obj, 0x22c) + 7 + FIELD(obj, 0x22c) / 2;
        ((FettDrawTextFn)g_fettTextSvc[6])(-1, dst, &vis, obj->rect.x + 7, lineY, FIELD(obj, 0x214), FIELD(obj, 0x218),
                                           0x40, 0, i == FIELD(obj, 0x228) ? FCHARS(obj, 0x1e0) : FCHARS(obj, 0x1f5));
        char *text = (char *)FIELD(obj, 0x20c);
        s32 end = FIELD(obj, 0x238 + i * 4) + FIELD(obj, 0x288 + i * 4);
        char saved = text[end];
        text[end] = 0;
        ((FettDrawTextFn)g_fettTextSvc[6])(-1, dst, &vis, obj->rect.x + FIELD(obj, 0x230) + 0xe, lineY, FIELD(obj, 0x214),
                                           FIELD(obj, 0x218), 0x40, 0, text + FIELD(obj, 0x238 + i * 4));
        text[end] = saved;
    }
    return 0;
}
RE_HOOK(0x004FA683, FettRadio_Draw);
