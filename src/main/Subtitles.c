// main/Subtitles.c: subtitle state for spoken lines. Original source path
// D:\Scoundrel\Code\RoguePC\src\main\Subtitles.c.
//
// The subtitle text lives in one text layer (font 0xb, layer 0). Subtitles_Update lays the line out
// in pages of up to three display lines, and advances page by page in step with the speech playback.
#include "re/hook.h"
#include "main/gsys_decl.h"
#include "frontend/fonts.h"

#include <stdint.h>

typedef struct SubtitleState SubtitleState;
struct SubtitleState {          // 0x20 bytes, gsys_malloc'd by Subtitles_Init, pointer at 007041c8
    uint16_t textIndex;         // 0xffff = none
    uint8_t  laidOut;           // Update has laid the line out
    uint8_t  page;              // 0 = waiting for speech to start, n = n-th page being shown
    uint8_t  lineCount;         // display lines of the whole text
    uint8_t  lineHeight;        // pixel advance of one line (measured in Init)
    uint8_t  pad06[2];
    int32_t  speechId;          // speech player id of the line shown
    int16_t  yOffset;           // vertical scroll of the current page
    uint16_t glyphsDone;        // glyphs of the text already shown or being shown
    uint16_t glyphsTotal;       // glyph count of the whole text
    int16_t  x;                 // (x+0x18)*screenW/640
    int16_t  y;                 // y*screenH/480
    int16_t  width;             // screenW*0x128/640 - x
    f32      timer;             // time left on the current page
    f32      duration;          // total playing time of the line
};
_Static_assert(sizeof(SubtitleState) == 0x20, "SubtitleState");

#define g_subtitle       RE_GLOBAL(0x007041C8, SubtitleState*)
#define g_subtitleWindow RE_GLOBAL(0x007041CC, uint16_t)

RE_FUNC(0x0046CA7A, int16_t, __cdecl, App_GetScreenWidth, (void));
RE_FUNC(0x0046CA85, int16_t, __cdecl, App_GetScreenHeight, (void));
RE_FUNC(0x0048CD69, void, __cdecl, TextRes_DecodeSay, (int index));
RE_FUNC(0x0059D9A3, float, __fastcall, SpeechPlayer_GetProgress, (int id, float* durationSec));
RE_FUNC(0x0048CD17, void, __cdecl, TextRes_LoadSay, (const char* fileName));
RE_FUNC(0x00432E3A, uint8_t*, __cdecl, Subtitles_GetCharMap, (uint8_t fontId));   // Font_GetCharMap
char* __cdecl TextRes_GetSayString();                                               // main/TextResource.c

// Draw context passed by the HUD / pause code: layer list head at +8, screen size at +0x10/+0x14.
typedef struct SubtitleDrawCtx SubtitleDrawCtx;
struct SubtitleDrawCtx {
    uint8_t   pad00[8];
    FontLayer* layerHead;
    uint32_t  pad0c;
    int32_t   width;
    int32_t   height;
};

// Size of the screen the text is laid out for.
#ifdef RE_ENHANCEMENTS
// The original lays the text out in pixels of the screen, so it shrinks as the resolution grows. Above 480 lines it is
// laid out for 640x480 and scaled in Subtitles_Draw, like the pause menu (score.c, Hud_Draw).
static bool Subtitles_Scaled(void) { return (uint16_t)App_GetScreenHeight() > 480; }
static int32_t Subtitles_LayoutWidth(void) { return Subtitles_Scaled() ? 640 : (uint16_t)App_GetScreenWidth(); }
static int32_t Subtitles_LayoutHeight(void) { return Subtitles_Scaled() ? 480 : (uint16_t)App_GetScreenHeight(); }
#else
static int32_t Subtitles_LayoutWidth(void) { return (uint16_t)App_GetScreenWidth(); }
static int32_t Subtitles_LayoutHeight(void) { return (uint16_t)App_GetScreenHeight(); }
#endif

// 0048bc6e: window placement, scaled from 640x480 to the screen.
void __cdecl Subtitles_SetPosition(int16_t x, int16_t y)
{
    uint16_t w = (uint16_t)Subtitles_LayoutWidth();
    g_subtitle->x = (int16_t)((int)(w * (x + 0x18)) / 0x280);
    uint16_t h = (uint16_t)Subtitles_LayoutHeight();
    g_subtitle->y = (int16_t)((int)(h * (int)y) / 0x1E0);
    w = (uint16_t)Subtitles_LayoutWidth();
    g_subtitle->width = (int16_t)((int)(w * 0x128) / 0x280) - g_subtitle->x;
}
RE_HOOK(0x0048BC6E, Subtitles_SetPosition);

// 0048bcec: destroy the text window and free the state.
void __cdecl Subtitles_Shutdown()
{
    Font_Detach(g_subtitleWindow);
    gsys_free(g_subtitle);
}
RE_HOOK(0x0048BCEC, Subtitles_Shutdown);

// 0048bd0c: show voice_TXT line textIndex while speech id speechHandle plays.
void __cdecl Subtitles_Show(uint16_t textIndex, int speechHandle)
{
    g_subtitle->textIndex = textIndex;
    TextRes_DecodeSay(textIndex);
    g_subtitle->speechId = speechHandle;
    g_subtitle->page = 0;
    g_subtitle->laidOut = 0;
}
RE_HOOK(0x0048BD0C, Subtitles_Show);

// 0048bd4d (Ghidra attributes it to the next function)
void __cdecl Subtitles_Clear()
{
    g_subtitle->textIndex = 0xFFFF;
}
RE_HOOK(0x0048BD4D, Subtitles_Clear);

// 0048bb70: load voice_TXT, allocate the state and set up font window 0xb with one layer.
void __cdecl Subtitles_Init()
{
    uint8_t colour[4] = { 0xE1, 0xAF, 0x00, 0xFF };
    TextRes_LoadSay("voice_TXT");
    g_subtitle = (SubtitleState*)gsys_malloc(0x20, 0);
    if (!g_subtitle)
        gsys_AssertFail("sub != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\Subtitles.c", 0x35);
    g_subtitle->textIndex = 0xFFFF;
    Subtitles_SetPosition(0, 0);
    g_subtitleWindow = 0xB;
    Font_Load(NULL, g_subtitleWindow, 1, 300);
    Font_SetLayoutMode(1, 0, 0);
    Font_SetLayerColour(g_subtitleWindow, 0, colour);
    // Lay out "A\nA" once to measure the line height.
    Font_SetText(g_subtitleWindow, (char*)"A\nA", 0, -100, 10);
    FontLayer* layer = Font_GetLayer(g_subtitleWindow, 0);
    layer->flags |= 0x20;
    g_subtitle->lineHeight = ((uint8_t*)layer->offsets)[6];     // y of the second glyph
}
RE_HOOK(0x0048BB70, Subtitles_Init);

// 0048bd5c: link the subtitle layer into the draw list and place it (centred on the screen).
void __cdecl Subtitles_Draw(SubtitleDrawCtx* ctx)
{
    SubtitleState* st = g_subtitle;
    if (st->textIndex == 0xFFFF || st->page <= 0)
        return;
    FontLayer* layer = Font_GetLayer(g_subtitleWindow, 0);
    layer->next = ctx->layerHead;
    if (layer->next)
        layer->next->prev = layer;
    layer->prev = NULL;
    ctx->layerHead = layer;
    int32_t width = ctx->width;
    int32_t height = ctx->height;
#ifdef RE_ENHANCEMENTS
    const f32 scaleX = (f32)(uint16_t)App_GetScreenWidth() / (f32)Subtitles_LayoutWidth();
    const f32 scaleY = (f32)(uint16_t)App_GetScreenHeight() / (f32)Subtitles_LayoutHeight();
    width = (int32_t)((f32)width / scaleX);
    height = (int32_t)((f32)height / scaleY);
#endif
    layer->x = (float)((-width) / 2 + st->x);
    layer->y = (float)(height / 2 + st->y + st->yOffset);
    // Lines 0x222 / 0x223 are centred on the glyph extent instead (offsets[n-1].x, 5 * spacing).
    if (st->textIndex == 0x222 || st->textIndex == 0x223)
        layer->x = (float)(width / 2 - layer->offsets[(layer->numChars - 1) * 2]
                           - layer->offsets[2] * 5);
#ifdef RE_ENHANCEMENTS
    layer->x *= scaleX;
    layer->y *= scaleY;
    layer->scaleX = scaleX;
    layer->scaleY = scaleY;
#endif
}
RE_HOOK(0x0048BD5C, Subtitles_Draw);

// 0048be89: per frame. Lays the text out in pages of up to 3 lines (first call), starts the page timer
// when the speech starts playing, and shows the next page whenever the timer runs out.
void __cdecl Subtitles_Update(float dt)
{
    SubtitleState* st = g_subtitle;
    int32_t maxWidth = st->width;
    if (st->textIndex == 0xFFFF)
        return;
    const char* text = TextRes_GetSayString();
    if (!text)
        return;
    FontLayer* layer;

    if (!st->laidOut) {
        // Word wrap by hand: glyph offsets are (x, y) s16 pairs.
        layer = Font_SetText(g_subtitleWindow, (char*)text, 0, (int16_t)(Subtitles_LayoutWidth() * -100 / 640), 10);
        layer = Font_GetLayer(g_subtitleWindow, 0);
        if (layer->numChars == 0) {
            st->textIndex = 0xFFFF;
            return;
        }
        st->laidOut = 1;
        st->glyphsDone = 0;
        int16_t* off = layer->offsets;
        int32_t shift = 0, lineY = 0, lastSpace = 0, glyph = 0;
        for (int32_t i = 0; text[i]; i++) {
            if (text[i] == ' ')
                lastSpace = glyph;
            uint8_t* charMap = Subtitles_GetCharMap((uint8_t)g_subtitleWindow);
            if (charMap[(uint8_t)text[i]] == 0xFF)
                continue;                       // character without a glyph
            off[glyph * 2] = (int16_t)(off[glyph * 2] - shift);
            if (off[glyph * 2] > maxWidth) {
                lineY += st->lineHeight;
                shift += off[lastSpace * 2];
                for (int32_t j = glyph; j >= lastSpace; j--) {
                    off[j * 2] = (int16_t)(off[j * 2] - off[lastSpace * 2]);
                    off[j * 2 + 1] = (int16_t)lineY;
                }
            }
            off[glyph * 2 + 1] = (int16_t)lineY;
            glyph++;
        }
        st->lineCount = (uint8_t)(lineY / st->lineHeight + 1);
        st->glyphsTotal = layer->numChars;
        st->page = 0;
    }

    if (st->page == 0) {
        if (st->textIndex == 0x222 || st->textIndex == 0x223) {
            st->timer = 0.0f;
            st->duration = 2000000.0f;          // effectively forever
            st->page = 1;
        } else {
            float length;
            float progress = SpeechPlayer_GetProgress(st->speechId, &length);
            if (progress > 0.0f) {              // speech has started: take its length
                st->timer = 0.0f;
                st->duration = length;
                st->page = 1;
            }
        }
    }

    if (st->page <= 0)
        return;
    st->timer -= dt;
    if (!(st->timer <= 0.0f))
        return;

    layer = Font_GetLayer(g_subtitleWindow, 0);
    if (st->glyphsDone >= st->glyphsTotal) {
        st->textIndex = 0xFFFF;                 // all pages shown
        Font_GetLayer(g_subtitleWindow, 0);
        return;
    }
    if (st->page > 1) {                         // skip the glyphs of the previous page
        layer->materials += layer->numChars;
        layer->offsets += layer->numChars * 2;
    }
    int32_t pageY = layer->offsets[1];
    int32_t n = 1;
    int32_t lines = 1;
    while (st->glyphsDone + n < st->glyphsTotal) {
        if (layer->offsets[n * 2 + 1] > pageY) {
            if (lines >= 3)
                break;
            pageY = layer->offsets[n * 2 + 1];
            lines++;
        }
        n++;
    }
    st->glyphsDone = (uint16_t)(st->glyphsDone + n);
    layer->numChars = (uint16_t)n;
    st->yOffset = (int16_t)-(pageY + st->lineHeight);
    if (st->glyphsDone >= st->glyphsTotal)
        st->timer += 0.5f;                      // (overwritten below, as in the original)
    else
        st->page++;
    st->timer = (float)((double)lines * st->duration / st->lineCount);
}
RE_HOOK(0x0048BE89, Subtitles_Update);
