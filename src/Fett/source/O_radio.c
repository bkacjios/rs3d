// Fett/source/O_radio.c (assert path): the RADIO class (struct in O_radio.h): Create, Destroy, the
// script text reader/writer and Draw.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"
#include "O_radio.h"

#define g_radioScriptLine RE_ARRAY(0x0066DA48, char)
#define g_radioWord RE_ARRAY(0x0066C6C0, char)
#define g_radioDefTextColor RE_GLOBAL(0x0061424C, s32)   // colours of a new radio button: white
#define g_radioDefTextBack  RE_GLOBAL(0x00614250, s32)   // ... black
#define RADIO_FILE "D:\\Scoundrel\\Code\\Fett\\source\\O_radio.c"

// 004f9c88
s32 __cdecl FettRadio_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, sizeof(FettRadio), RE_ADDR(0x00614338), 0xb4);
    if (r != 0)
        return r;
    FettRadio *self = (FettRadio *)*out;
    self->textColor = g_radioDefTextColor;
    self->textBack = g_radioDefTextBack;
    self->borderColor = -1;
    self->borderGap = 1;
    Crt_Strcpy(self->onText, "On");
    Crt_Strcpy(self->offText, "Off");
    return 0;
}
RE_HOOK(0x004F9C88, FettRadio_Create);

// 004f9d51
void __cdecl FettRadio_Destroy(FettObject **obj)
{
    FettRadio *self = (FettRadio *)*obj;
    if (obj == 0) {
        Insane_ErrorPrintf("%s line %d: Free Null handle.", RADIO_FILE, 0xd2);
    } else if (self == 0) {
        Insane_ErrorPrintf("%s line %d: Free Null object.", RADIO_FILE, 0xd3);
    } else {
        if (self->text != 0) {
            if (self->text != 0)
                g_fettMem->Free(self->text, RADIO_FILE, 0xd5);
            self->text = 0;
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
    FettRadio *self = (FettRadio *)obj;
    if (self->text != 0) {
        if (self->text != 0)
            g_fettMem->Free(self->text, RADIO_FILE, 0xed);
        self->text = 0;
    }
    g_fettFile->Gets(file, g_radioScriptLine, 0xc7);
    Crt_Sscanf(g_radioScriptLine, "%ld %lx", &self->unk_210, &self->textColor);
    g_fettFile->Gets(file, g_radioScriptLine, 0x4f);
    FettDb_ReadRecordRef(self->onText, FettSkipTokens(g_radioScriptLine, 0));
    g_fettFile->Gets(file, g_radioScriptLine, 0x4f);
    FettDb_ReadRecordRef(self->offText, FettSkipTokens(g_radioScriptLine, 0));
    g_fettFile->Gets(file, g_radioScriptLine, 0x4f);
    g_fettFile->Gets(file, g_radioScriptLine, 0x4f);
    g_fettFile->Gets(file, g_radioScriptLine, 0xc7);
    s32 total = 0;
    s32 pos = g_fettFile->Tell(file);
    while (radioLineIsText(file))
        total += strlen(g_radioScriptLine);
    self->text = g_fettMem->Alloc(total + 1, RADIO_FILE, 0x115);
    if (self->text == 0) {
        g_fettFile->Gets(file, g_radioScriptLine, 0x4f);
        Insane_ErrorPrintf("Can't allocate memory for radio text buffer");
        return -1;
    }
    g_fettFile->Seek(file, pos, 0);
    char *text = self->text;
    text[0] = 0;
    while (radioLineIsText(file))
        Crt_Strcat(text, g_radioScriptLine);
    return 0;
}
RE_HOOK(0x004F9E13, FettRadio_ReadScript);

// 004fa0dd
s32 __cdecl FettRadio_WriteScript(void *file, FettObject *obj, s32 indent)
{
    FettRadio *self = (FettRadio *)obj;
    char pad[80];
    FettClassIndent(pad, indent, STR(RE_ADDR(0x006144DC)));
    g_fettFile->Printf(file, "%s   %ld %lx\n", pad, self->unk_210, self->textColor);
    g_fettFile->Printf(file, "%s   %s\n", pad, self->onText);
    g_fettFile->Printf(file, "%s   %s\n", pad, self->offText);
    g_fettFile->Printf(file, "%s   \n", pad);
    g_fettFile->Printf(file, "%s   \n", pad);
    g_fettFile->Printf(file, "%s   TSTART\n", pad);
    if (self->text != 0) {
        char *text = self->text;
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

// 004fa683: RADIO draw: the shade and editor frame, then one line per entry: the caption (onText when the line is
// the chosen one, else offText) at the left and the entry's own text (a slice of `text`, temporarily
// terminated in place) after the caption column (captionWidth).
// As in the original, the rectangle is only computed when `clip` is given (without a clip it stays uninitialised).
s32 __cdecl FettRadio_Draw(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b)
{
    FettRadio *self = (FettRadio *)obj;
    InsaneRect vis;
    if (clip != 0) {
        vis.x = obj->rect.x - obj->borderGap - obj->borderWidth;
        vis.y = obj->rect.y - obj->borderGap - obj->borderWidth;
        vis.w = obj->rect.w + (obj->borderGap + obj->borderWidth) * 2;
        vis.h = obj->rect.h + (obj->borderGap + obj->borderWidth) * 2;
        s32 r = Fett_RectIntersect(&vis, &vis, clip);
        if (r != 0)
            return r;
    }
    Fett_DrawShade(obj, dst, &vis, obj->rect.x, obj->rect.y, obj->rect.w, obj->rect.h, (u32)obj->backColor >> 24);
    Fett_DrawEditorFrame(obj, dst, &vis, obj->rect.x, obj->rect.y, obj->rect.w, obj->rect.h, (u32)obj->borderColor >> 24);
    for (s32 i = 0; i < self->lineCount; i++) {
        s32 lineY = obj->rect.y + i * self->lineHeight + 7 + self->lineHeight / 2;
        ((FettDrawTextFn)g_fettTextSvc[6])(FETT_CURRENT_FONT, dst, &vis, obj->rect.x + 7, lineY, self->textColor, self->textBack,
                                           0x40, 0, i == self->value ? self->onText : self->offText);
        char *text = self->text;
        s32 end = self->lineStart[i] + self->lineLength[i];
        char saved = text[end];
        text[end] = 0;
        ((FettDrawTextFn)g_fettTextSvc[6])(FETT_CURRENT_FONT, dst, &vis, obj->rect.x + self->captionWidth + 0xe, lineY, self->textColor,
                                           self->textBack, 0x40, 0, text + self->lineStart[i]);
        text[end] = saved;
    }
    return 0;
}
RE_HOOK(0x004FA683, FettRadio_Draw);
