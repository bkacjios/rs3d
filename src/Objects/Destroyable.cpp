// Object type Destroyable (original src/Objects/Destroyable.c, actor handler 0x0049B430).
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x0049C36E: one-shot positional sound `fxId` at the object (vars starts with the frame)
void __cdecl Destroyable_PlaySfx(void* vars, u16 fxId)
{
    Obj_PlaySfx3D(static_cast<HalVec3*>(vars), 24.0f, 0.8f, fxId, 0x7f, 0x50);
}
RE_HOOK(0x0049C36E, Destroyable_PlaySfx);

// 0x0049C399: swaps a building to its wreck model: the instance is freed and a new one created by the actor's type (+0x90:
// 1..3 "bld_a/b/c_dst", 4 "fueltnk_dst", 5 none (returns 0), else the actor's own model name at +0x5c); the node matrix is
// rebuilt from the actor (scale +0x94/+0x98/+0x9c as 0.25 * value, or the model radius * +0x28/+0x2c/+0x30, rotations
// +0x1c/+0x20/+0x24, translation = vars position), and the object is put in the draw list.
u8 __cdecl Destroyable_SwapModel(GameObj* obj, void* vars)
{
    u8* a = VarAt<u8*>(vars, 0x34);
    f32 radius = *(f32*)(*(u8**)VarAt<void*>(vars, 0x30) + 0x34);
    Model_FreeInst(VarAt<ModelInst*>(vars, 0x30));
    const char* name;
    switch (*(u32*)(a + 0x90) - 1) {
    case 0: name = "bld_a_dst"; break;
    case 1: name = "bld_b_dst"; break;
    case 2: name = "bld_c_dst"; break;
    case 3: name = "fueltnk_dst"; break;
    case 4: VarAt<u32>(vars, 0x30) = 0; return 0;
    default: name = *(const char**)(a + 0x5c);
    }
    obj->inst = nullptr;
    VarAt<ModelInst*>(vars, 0x30) = Model_CreateInst(const_cast<char*>(name));
    if (VarAt<ModelInst*>(vars, 0x30) == nullptr)
        Assert_Fail("generic->inst != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GenericDestroyable.c", 0x5b);
    f32 sz = *(f32*)(a + 0x9c) != 0.0f ? *(f32*)(a + 0x9c) * 0.25f : 1.0f * *(f32*)(a + 0x30) * radius;
    f32 sy = *(f32*)(a + 0x98) != 0.0f ? *(f32*)(a + 0x98) * 0.25f : 1.0f * *(f32*)(a + 0x2c) * radius;
    f32 sx = *(f32*)(a + 0x94) != 0.0f ? *(f32*)(a + 0x94) * 0.25f : 1.0f * *(f32*)(a + 0x28) * radius;
    HalMatrix* m = reinterpret_cast<HalMatrix*>(VarAt<u8*>(vars, 0x30) + 0x28);
    hal_MtxSetScale(m, sx, sy, sz);
    hal_MtxRotateX(m, *(f32*)(a + 0x1c));
    hal_MtxRotateY(m, *(f32*)(a + 0x20));
    hal_MtxRotateZ(m, *(f32*)(a + 0x24));
    hal_MtxAddTranslation(m, VarAt<f32>(vars, 0), VarAt<f32>(vars, 4), VarAt<f32>(vars, 8));
    List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
    return 1;
}
RE_HOOK(0x0049C399, Destroyable_SwapModel);
