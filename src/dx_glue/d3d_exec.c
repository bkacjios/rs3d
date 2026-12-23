// Direct3D 6 backend: display-list interpreter d3d_ExecuteDL (0x00578c60, 2640 bytes) and its state ops.
// Ported from the disassembly. The primitive ops (d3d_Op*) are still original code and are called by address.
// Dispatch is via the jump table at 0x5795d8 / byte index table at 0x57965c (ops 0..0x53).
#include "re/hook.h"
#include "dx_glue/d3d.h"

RE_VAR(0x0073A500, D3DState, g_menuScaleD3D);
RE_VAR_DEF(0x0073A500, 0x288, D3DState, g_menuScaleD3D);
#define g_halWidth      RE_GLOBAL(0x007907e0, s16)
#define g_halModeHeight RE_GLOBAL(0x007907e6, s16)
#define g_halMaterials  RE_ARRAY(0x0079ae80, HalMaterial)
RE_VAR(0x0072BCC0, D3DTexRecord*[2048], g_d3dTextures);
RE_VAR(0x006D151C, HalMatrix44 *, g_projection);  // DLOP_PROJECTION
RE_VAR_DEF(0x006D151C, 0x4, HalMatrix44 *, g_projection);
#define g_clipMatrix    RE_GLOBAL(0x006d18b0, HalMatrix44)    // projection * DLOP_LOAD_MATRIX matrix

// Functions already ported in other files.
void hal_TimerStartRender(void);
void hal_TimerStopRender(void);
void __fastcall hal_Mtx44MulMtx(HalMatrix44* proj, HalMatrix* m, HalMatrix44* out);
void __fastcall d3d_SetViewport(HalDLViewport* cmd);
void __fastcall d3d_ApplyFog(HalDLViewport* vp);
void __fastcall d3d_ClearBorders(u16 x0, u16 y0, u16 x1, u16 y1);
void __fastcall d3d_Clear(HalDLClear* cmd);
void __fastcall d3d_SetDepthState(u8 zTest, u8 zWrite);
void d3d_AlphaBlendOff(void);
void d3d_AlphaBlendOn(void);
void light_InitPool(void);
void light_FreeObjectLights(void);
void light_Prepare(void);
void __fastcall light_SetAmbient(void* ctx);
void __fastcall light_SetMatrix(HalMatrix* m);
void __fastcall light_Add(HalLight* src, u8 viewLight);
void __fastcall light_SetVertexArrays(void* verts, u32 numVerts, u8 vertsFloat, void* normals, u32 numNormals,
                                      u8 normalsFloat);

void __cdecl d3d_TransformVertices(void* verts, u32 count, u8 isFloat);
void __fastcall d3d_DrawRect2D(u8* rgba, f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1);
void __fastcall d3d_OpTriG(HalDLTri* cmd);
void __fastcall d3d_OpTriGT(HalDLTriTex* cmd);
void __fastcall d3d_OpTriFT(HalDLTriFlatTex* cmd);
void __fastcall d3d_OpQuadG(HalDLQuad* cmd);
void __fastcall d3d_OpQuadF(HalDLQuadFlat* cmd);
void __fastcall d3d_OpQuadGT(HalDLQuadTex* cmd);
void __fastcall d3d_OpQuadFT(HalDLQuadFlatTex* cmd);

void __fastcall d3d_DrawHeightmap(const HeightPatch* patch, u8 textured);

// D3DState.flags
enum {
    D3DF_FIXED_DEPTH = 0x01,  // sky/fixed-depth mode (DLOP_RENDER_MODE flags bit 1)
    D3DF_CULL        = 0x04,
    D3DF_FOG         = 0x08,
    D3DF_DECAL_SORT  = 0x10,  // DLOP_SORT_PASS b1
    D3DF_ALPHA_BLEND = 0x20,  // alpha blending left on by a colour-keyed texture
    D3DF_LINEAR      = 0x40   // linear texture filtering (DLOP_RENDER_MODE flags bit 0 clear); selects uv set 1
};
// HalTexFlags bits tested here
enum { TEXF_CLAMP_V = 0x0100, TEXF_CLAMP_U = 0x0200, TEXF_ALPHA_MASK = 0xac00, TEXF_COLOURKEY = 0x4000 };
enum { ADDRCAPS_INDEPENDENTUV = 0x10, RASTERCAPS_WBUFFER = 0x40000 };

static inline IDirect3DDevice3Vtbl* DevVtbl(void) { return g_menuScaleD3D.device->lpVtbl; }
static inline void SetRS(u32 state, u32 value) { DevVtbl()->SetRenderState(g_menuScaleD3D.device, state, value); }
static inline void SetTSS(u32 type, u32 value) { DevVtbl()->SetTextureStageState(g_menuScaleD3D.device, 0, type, value); }

// DLOP_RENDER_MODE (0x07): flags bit0 point sampling, bit1 fixed depth (sky), bit2 fog; b1 dither level.
static void ExecRenderMode(const HalDLRenderMode* cmd)
{
    u16 flags = cmd->flags;
    const f32* f = &cmd->fogStart;
    if (flags & 2) {
        if (f[0] < 0.0f) {
            g_menuScaleD3D.fixedZ = 0.0f;
            g_menuScaleD3D.fixedRhw = 1.0f;
        } else {
            g_menuScaleD3D.fixedZ = f[0];
            g_menuScaleD3D.fixedRhw = f[1] / f[2] * g_menuScaleD3D.zNear;
            // never below zNear/zFar (the stored f32 is compared against the extended-precision quotient)
            if (g_menuScaleD3D.fixedRhw < g_menuScaleD3D.zNear / g_menuScaleD3D.zFar)
                g_menuScaleD3D.fixedRhw = g_menuScaleD3D.zNear / g_menuScaleD3D.zFar;
        }
        g_menuScaleD3D.flags |= D3DF_FIXED_DEPTH;
    } else {
        g_menuScaleD3D.flags &= ~D3DF_FIXED_DEPTH;
    }
    u8 linear = !(flags & 1);
    u32 filter = linear ? 2 : 1;   // D3DTFG_LINEAR : D3DTFG_POINT
    SetTSS(D3DTSS_MAGFILTER, filter);
    SetTSS(D3DTSS_MINFILTER, filter);
    if (linear)
        g_menuScaleD3D.flags |= D3DF_LINEAR;
    else
        g_menuScaleD3D.flags &= ~D3DF_LINEAR;
    if (flags & 4) {
        g_menuScaleD3D.flags |= D3DF_FOG;
        SetRS(D3DRS_FOGENABLE, 1);
    } else {
        g_menuScaleD3D.flags &= ~D3DF_FOG;
        SetRS(D3DRS_FOGENABLE, 0);
    }
    u8 dither = cmd->dither;
    if (dither == 0)
        SetRS(D3DRS_DITHERENABLE, 0);
    else if (dither <= 3)
        SetRS(D3DRS_DITHERENABLE, 1);
}

// DLOP_BEGIN_VIEW (0x11): reset lights, clear the top/bottom borders, enable z buffer and shading.
static void ExecBeginView(void)
{
    light_InitPool();
    g_menuScaleD3D.lightingOn = 0;
    if (g_menuScaleD3D.borderTop)
        d3d_ClearBorders(0, 0, g_halWidth, g_menuScaleD3D.borderTop);
    if (g_menuScaleD3D.borderBottom) {
        u16 mh = g_halModeHeight;
        d3d_ClearBorders(0, mh - g_menuScaleD3D.borderBottom - 1, g_halWidth, mh);
    }
    if (g_menuScaleD3D.useZBuffer)
        SetRS(D3DRS_ZENABLE, (g_menuScaleD3D.hal_caps.dpcTriCaps.dwRasterCaps & RASTERCAPS_WBUFFER) ? 2 : 1);  // USEW : TRUE
    d3d_SetDepthState(1, 1);
    SetRS(D3DRS_TEXTUREPERSPECTIVE, 1);
    SetRS(D3DRS_SHADEMODE, 2);   // D3DSHADE_GOURAUD
}

// DLOP_BLEND (0x0e): 0 opaque, 1 alpha, 2 additive (only if the device allows it). Mode 0 leaves a blend
// that a colour-keyed texture switched on (flag 0x20) in place.
static void ExecBlend(u8 mode)
{
    if (mode == 0) {
        if (!(g_menuScaleD3D.flags & D3DF_ALPHA_BLEND))
            d3d_AlphaBlendOff();
    } else if (mode == 1) {
        d3d_AlphaBlendOn();
    } else if (mode == 2 && !g_menuScaleD3D.noAdditive) {
        SetRS(D3DRS_SRCBLEND, 2);    // D3DBLEND_ONE
        SetRS(D3DRS_DESTBLEND, 2);
        SetRS(D3DRS_ALPHABLENDENABLE, 1);
    }
}

// Tail shared by DLOP_MATERIAL and DLOP_TEXTURE: current material + ambient for lighting.
static void SetCurrentMaterial(u16 idx)
{
    g_menuScaleD3D.material = &g_halMaterials[idx];
    if (g_menuScaleD3D.lightingOn)
        light_SetAmbient(g_menuScaleD3D.material);
}

// DLOP_MATERIAL (0x0a): untextured material. Alpha test off, or blending off.
static void ExecMaterial(u16 idx)
{
    DevVtbl()->SetTexture(g_menuScaleD3D.device, 0, NULL);
    if (g_menuScaleD3D.useAlphaTest) {
        SetRS(D3DRS_ALPHATESTENABLE, 0);
    } else {
        d3d_AlphaBlendOff();
        g_menuScaleD3D.flags &= ~D3DF_ALPHA_BLEND;
    }
    SetCurrentMaterial(idx);
}

// DLOP_TEXTURE (0x0f): bind the material's texture and set addressing, colour-key blending, mip and uv scale.
static void ExecTexture(u16 idx)
{
    D3DTexRecord* tex = g_d3dTextures[g_halMaterials[idx].texture];
    g_menuScaleD3D.texture = tex;
    if (DevVtbl()->SetTexture(g_menuScaleD3D.device, 0, tex->d3dTex) != 0)
        return;   // material not updated on failure (kept)

    u16 tf = tex->flags;
    if (g_menuScaleD3D.hal_caps.dpcTriCaps.dwTextureAddressCaps & ADDRCAPS_INDEPENDENTUV) {
        SetTSS(D3DTSS_ADDRESSU, (tf & TEXF_CLAMP_U) ? 1 : 3);   // WRAP : CLAMP
        SetTSS(D3DTSS_ADDRESSV, (tf & TEXF_CLAMP_V) ? 1 : 3);
    } else {
        SetTSS(D3DTSS_ADDRESS, (tf & (TEXF_CLAMP_U | TEXF_CLAMP_V)) ? 1 : 3);
    }

    if (tf & TEXF_COLOURKEY) {
        if (g_menuScaleD3D.useAlphaTest) {
            SetRS(D3DRS_ALPHAFUNC, 5);   // D3DCMP_GREATER
            SetRS(D3DRS_ALPHATESTENABLE, 1);
        } else {
            d3d_AlphaBlendOn();
            g_menuScaleD3D.flags |= D3DF_ALPHA_BLEND;
        }
    } else if (g_menuScaleD3D.useAlphaTest) {
        SetRS(D3DRS_ALPHAFUNC, 8);       // D3DCMP_ALWAYS
        SetRS(D3DRS_ALPHATESTENABLE, 0);
    } else {
        d3d_AlphaBlendOff();
        g_menuScaleD3D.flags &= ~D3DF_ALPHA_BLEND;
    }

    SetTSS(D3DTSS_MIPFILTER, tex->mipCount == 1 ? 1 : 2);   // NONE : POINT

    int set = (g_menuScaleD3D.flags & D3DF_LINEAR) ? 1 : 0;
    g_menuScaleD3D.uOffset = tex->uBias[set];
    g_menuScaleD3D.vOffset = tex->vBias[set];
    g_menuScaleD3D.uScale = tex->uScale[set];
    g_menuScaleD3D.vScale = tex->vScale[set];
    SetCurrentMaterial(idx);
}

// DLOP_TEXENV (0x10): b1 0 = decal (texture only), 1 = modulate with vertex colour; b2 forces alpha handling
// for textures without a colour key.
static void ExecTexEnv(const u8* cmd)
{
    u8 mode = cmd[1];
    u16 tf = g_menuScaleD3D.texture->flags;
    if (mode == 0) {
        SetTSS(D3DTSS_COLORARG1, 2);   // D3DTA_TEXTURE
        SetTSS(D3DTSS_COLOROP, 2);     // SELECTARG1
        if ((tf & TEXF_COLOURKEY) || cmd[2]) {
            SetTSS(D3DTSS_ALPHAARG1, 2);
            SetTSS(D3DTSS_ALPHAOP, 2);
        }
    } else if (mode == 1) {
        SetTSS(D3DTSS_COLORARG1, 2);
        SetTSS(D3DTSS_COLORARG2, 0);   // D3DTA_DIFFUSE
        SetTSS(D3DTSS_COLOROP, 4);     // MODULATE
        if (tf & TEXF_COLOURKEY) {
            SetTSS(D3DTSS_ALPHAARG1, 2);
            SetTSS(D3DTSS_ALPHAOP, 2);
        } else if (cmd[2]) {
            if (tf & TEXF_ALPHA_MASK) {
                SetTSS(D3DTSS_ALPHAARG1, 2);
                SetTSS(D3DTSS_ALPHAARG2, 0);
                SetTSS(D3DTSS_ALPHAOP, 4);
            } else {
                SetTSS(D3DTSS_ALPHAARG1, 0);
                SetTSS(D3DTSS_ALPHAOP, 2);
            }
        }
    }
}

// 00578c60: run a display list. dl = first command; commands live in HalDLBlocks chained
// by DLOP_NEXT_BLOCK. Returns 0 if BeginScene fails, else 1. Quirk kept: the CALL stack has 9 entries and
// is not bounds-checked. An unknown opcode makes the original spin forever; here it ends the list.
u32 __fastcall d3d_ExecuteDL(u8* dl)
{
    struct { u8* ret; HalDLBlock* block; } stack[9];
    u8 depth = 0;

    hal_TimerStartRender();
    if (DevVtbl()->BeginScene(g_menuScaleD3D.device) != 0) {
        DevVtbl()->EndScene(g_menuScaleD3D.device);
        return 0;
    }
    HalDLBlock* block = HAL_DL_BLOCK(dl);
    u8* p = dl;
    for (;;) {
        u8 op = *p;
        if (op == DLOP_NEXT_BLOCK) {
            block = block->next;
            p = block->data;
            continue;
        }
        switch (op) {
        case DLOP_END:
            if (depth == 0)
                goto done;
            depth--;
            p = stack[depth].ret;
            block = stack[depth].block;
            continue;
        case DLOP_CALL:
            stack[depth].ret = p + sizeof(HalDLPointer);
            stack[depth].block = block;
            depth++;
            p = ((HalDLPointer*)p)->list;
            block = HAL_DL_BLOCK(p);
            continue;
        case DLOP_JUMP:
            p = ((HalDLPointer*)p)->list;
            block = HAL_DL_BLOCK(p);
            continue;
        case DLOP_CLEAR:
            d3d_Clear((HalDLClear*)p);
            p += 8;
            break;
        case DLOP_VIEWPORT:
            d3d_SetViewport((HalDLViewport*)p);
            d3d_ApplyFog((HalDLViewport*)p);
            p += 0x14;
            break;
        case DLOP_LOAD_MATRIX:
            hal_Mtx44MulMtx(g_projection, ((HalDLPointer*)p)->matrix, &g_clipMatrix);
            p += sizeof(HalDLPointer);
            break;
        case DLOP_PROJECTION:
            g_projection = ((HalDLPointer*)p)->projection;
            p += sizeof(HalDLPointer);
            break;
        case DLOP_RENDER_MODE:
            ExecRenderMode((HalDLRenderMode*)p);
            p += 0x14;
            break;   // returns to 0x578ca6, past the depth reset at 0x578ca1: CALL depth is kept
        case DLOP_SORT_PASS:
            if (p[1])
                g_menuScaleD3D.flags |= D3DF_DECAL_SORT;
            else
                g_menuScaleD3D.flags &= ~D3DF_DECAL_SORT;
            p += 4;
            break;
        case DLOP_DEPTH:
            d3d_SetDepthState(p[2], p[1]);   // (ecx = b2, edx = b1) as the original passes them
            p += 4;
            break;
        case DLOP_MATERIAL:
            ExecMaterial(((HalDLHeader*)p)->w2);
            p += 4;
            break;
        case DLOP_VERTICES: {
            const HalDLVertices* v = (const HalDLVertices*)p;
            d3d_TransformVertices(v->verts, v->count, v->isFloat);
            if (g_menuScaleD3D.lightingOn && v->normalCount)
                light_SetVertexArrays(v->verts, v->count, v->isFloat, v->normals, v->normalCount,
                                      v->b2);
            p += sizeof(HalDLVertices);
            break;
        }
        case DLOP_SCREEN: {
            const f32* f = &((const HalDLScreen*)p)->centerX;
            g_menuScaleD3D.screenX = f[0];
            g_menuScaleD3D.screenY = f[1];
            g_menuScaleD3D.halfWidth = f[2] * 0.5f;
            g_menuScaleD3D.halfHeight = f[3] * 0.5f;
            p += 0x14;
            break;
        }
        case DLOP_CULL:
            if (p[1]) {
                SetRS(D3DRS_CULLMODE, 2);   // D3DCULL_CW
                g_menuScaleD3D.flags |= D3DF_CULL;
            } else {
                SetRS(D3DRS_CULLMODE, 1);   // D3DCULL_NONE
                g_menuScaleD3D.flags &= ~D3DF_CULL;
            }
            p += 4;
            break;
        case DLOP_BLEND:
            ExecBlend(p[1]);
            p += 4;
            break;
        case DLOP_TEXTURE:
            ExecTexture(((HalDLHeader*)p)->w2);
            p += 4;
            break;
        case DLOP_TEXENV:
            ExecTexEnv(p);
            p += 4;
            break;
        case DLOP_BEGIN_VIEW:
            ExecBeginView();
            p += 4;
            break;
        case DLOP_TRI_G:
            d3d_OpTriG((HalDLTri*)p);
            p += 0x20;
            break;
        case DLOP_TRI_GT:
            d3d_OpTriGT((HalDLTriTex*)p);
            p += 0x38;
            break;
        case DLOP_TRI_F:   // uses the gouraud handler (kept), command is 0x14 bytes
            d3d_OpTriG((HalDLTri*)p);
            p += 0x14;
            break;
        case DLOP_TRI_FT:
            d3d_OpTriFT((HalDLTriFlatTex*)p);
            p += 0x2c;
            break;
        case DLOP_QUAD_G:
            d3d_OpQuadG((HalDLQuad*)p);
            p += 0x28;
            break;
        case DLOP_QUAD_GT:
            d3d_OpQuadGT((HalDLQuadTex*)p);
            p += 0x48;
            break;
        case DLOP_QUAD_F:
            d3d_OpQuadF((HalDLQuadFlat*)p);
            p += 0x14;
            break;
        case DLOP_QUAD_FT:
            d3d_OpQuadFT((HalDLQuadFlatTex*)p);
            p += 0x34;
            break;
        case DLOP_RECT2D: {
            HalDLRect* r = (HalDLRect*)p;
            d3d_DrawRect2D(&r->r, r->x0, r->y0, r->x1, r->y1, r->u0, r->v0, r->u1, r->v1);
            p += 0x28;
            break;
        }
        case DLOP_HEIGHTMAP:
            d3d_DrawHeightmap(&((HalDLHeightmap*)p)->patch, ((HalDLHeightmap*)p)->textured);
            p += sizeof(HalDLHeightmap);
            break;
        case DLOP_LIGHT:
            light_Add(&((HalDLLight*)p)->light, ((HalDLLight*)p)->viewLight);
            p += sizeof(HalDLLight);
            break;
        case DLOP_POP_LIGHTS:
            light_FreeObjectLights();
            p += 4;
            break;
        case DLOP_LIGHTING:
            g_menuScaleD3D.lightingOn = p[1];
            if (p[1])
                light_Prepare();
            p += 4;
            break;
        case DLOP_LIGHT_MATRIX:
            light_SetMatrix(((HalDLPointer*)p)->matrix);
            p += sizeof(HalDLPointer);
            break;
        default:
            goto done;
        }
    }
done:
    DevVtbl()->EndScene(g_menuScaleD3D.device);
    hal_TimerStopRender();
    return 1;
}
RE_HOOK(0x00578C60, d3d_ExecuteDL);

// 00578c50: jump to d3d_ExecuteDL (what hal_EndFrame calls).
u32 __fastcall d3d_RenderFrame(u8* dl)
{
    return d3d_ExecuteDL(dl);
}
RE_HOOK(0x00578C50, d3d_RenderFrame);
