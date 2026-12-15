// HAL materials (hal/hal_material.c, 0x00569900..0x00569b00).
//
// A material is a slot in g_halMaterials[0x800] (0x24 bytes each): flags (0 = free, bit0 =
// textured), a backend texture handle, UV scale, and a 16-char name. Slot 0 is "mat_default".
// Textures themselves live in the active backend (Glide cache or D3D surfaces) and are created
// by hal_TexCreate (00569700).
#include <string.h>
#include "re/hook.h"
#include "renderer/hal.h"

#define g_halMaterials RE_ARRAY(0x0079ae80, HalMaterial)   // [0x800]

RE_FUNC(0x0059DCF0, void, __cdecl, hal_AssertFail, (const char* expr, const char* file, int line));
RE_FUNC(0x00569700, u16, __fastcall, hal_TexCreate,
        (u16 oldTex, u8** mipData, u8* palette, u16 w, u16 h, u16 flags, u8 mipCount, u8 alphaPlaneShift,
         u32* colourKey, char* name));
RE_FUNC(0x005697b0, u8, __fastcall, hal_TexCheckFlags, (u16 tex, u16 flags));
RE_FUNC(0x005697e0, u32, __fastcall, hal_MaterialFree, (u16 mat));
RE_FUNC(0x00569880, u8, __fastcall, hal_MaterialGetTexSize, (u16 mat, u16* outW, u16* outH));

enum { HAL_NAME_MAX = 16, HAL_MAT_INVALID = 0xffff };

// 00569900: store a material in slot idx.
//   tmpl     material description; written to the slot (tmpl itself is modified: texture handle,
//            textured flag, and the defaults when reset is set).
//   tex      optional texture to create; NULL keeps whatever tmpl->texture says.
//   reset    1: first reset tmpl to defaults (flags 2, scale 1.0, no extra data).
//   reuseTex 1: pass the slot's current texture handle to hal_TexCreate so the backend replaces
//            that texture in place (used by hal_MaterialReload).
// Returns idx, or 0xffff when idx is invalid or the texture could not be created. The 16-char
// names are not NUL-terminated at full length; the original strlen()s past the field (kept).
u32 __fastcall hal_MaterialCreate(u32 idx, HalMaterial* tmpl, HalTexInfo* tex, u8 reset, u8 reuseTex)
{
    if (idx == 0x800 || idx == 0xffff)
        return HAL_MAT_INVALID;
    if (strlen(tmpl->name) > HAL_NAME_MAX)
        hal_AssertFail("strlen(newmat->name)<=16", "hal_material.c", 0xf7);
    if (reset) {
        tmpl->unk_0c = 0;
        tmpl->scaleU = 1.0f;
        tmpl->scaleV = 1.0f;
        tmpl->unk_10 = 0;
        tmpl->flags = 2;
    }
    if (tex) {
        if (strlen(tex->name) > HAL_NAME_MAX)
            hal_AssertFail("strlen(texinfo->name)<=16", "hal_material.c", 0x108);
        u16 oldTex = reuseTex ? g_halMaterials[idx].texture : (u16)0xffff;
        u16 handle = hal_TexCreate(oldTex, tex->mip, tex->palette, tex->width, tex->height, tex->flags,
                                   tex->mipCount, tex->alphaPlaneShift, &tex->colourKey, tex->name);
        if (handle == 0xffff)
            return HAL_MAT_INVALID;
        tmpl->flags |= 1;
        tmpl->texture = handle;
    }
    g_halMaterials[idx] = *tmpl;
    return (u16)idx;
}
RE_HOOK(0x00569900, hal_MaterialCreate);

// 00569a20: replace an existing material. If the new texture has the same size and compatible
// flags the backend texture is updated in place; otherwise the old material is freed first.
// Returns the slot index or 0xffff (slot unused / free failed).
u32 __fastcall hal_MaterialReload(u32 idx, HalMaterial* tmpl, HalTexInfo* tex, u32 reset)
{
    u32 slot = idx & 0xffff;
    u16 flags = g_halMaterials[slot].flags;
    if (flags == 0)
        return HAL_MAT_INVALID;
    if (flags & 1) {
        if (tex) {
            u16 w, h;
            hal_MaterialGetTexSize((u16)idx, &w, &h);
            if (w == tex->width && h == tex->height && hal_TexCheckFlags(g_halMaterials[slot].texture, tex->flags))
                return hal_MaterialCreate(slot, tmpl, tex, (u8)reset, 1);
        }
    } else if (!tex) {
        return hal_MaterialCreate(slot, tmpl, NULL, (u8)reset, 0);
    }
    if (!(u8)hal_MaterialFree((u16)idx))
        return HAL_MAT_INVALID;
    return hal_MaterialCreate(slot, tmpl, tex, (u8)reset, 0);
}
RE_HOOK(0x00569a20, hal_MaterialReload);

// 00569b00: slot index of the used material whose name matches (first 16 chars), or 0xffff.
u16 __fastcall hal_MaterialFind(char* name)
{
    for (u16 i = 0; i < 0x800; i++) {
        if (g_halMaterials[i].flags != 0 && strncmp(g_halMaterials[i].name, name, HAL_NAME_MAX) == 0)
            return i;
    }
    return 0xffff;
}
RE_HOOK(0x00569b00, hal_MaterialFind);
