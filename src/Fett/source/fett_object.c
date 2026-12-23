// Fett/source/object.c (file name from the assert strings): operations over the global screen object
// list (head 0x7085f0, tail marker 0x7085f8). Flag 4 of FettObject.flags means "selected in the editor".
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"
RE_VAR(0x00659998, FettObject *, g_objLastSetNull);

RE_FUNC(0x00550950, void, __cdecl, Insane_ErrorPrintf, (const char *fmt, ...));
RE_FUNC(0x0059EC10, char *, __cdecl, Crt_Strcpy, (char *dst, const char *src));
RE_FUNC(0x004ECC05, void, __cdecl, FettObject_Destroy, (FettObject * obj));
RE_FUNC(0x004F03C8, void, __cdecl, FettObject_Relayout, (FettObject * obj, s32 ticks, s32 invalidate, s32 force));

#define OBJ_HEAD  ((LecNode *)&g_fettObjList)   // sentinel before the first object (succ = first)
#define OBJ_TAIL  ((LecNode *)&g_fettObjList.last)   // sentinel after the last object (pred = last)
#define OBJ_FIRST ((FettObject *)OBJ_HEAD->succ)
#define OBJ_NEXT(o) ((FettObject *)((o)->node.succ))
#define OBJ_END   ((FettObject *)OBJ_TAIL)

#define F_SELECTED 0x004
#define F_DISABLED 0x100
#define F_LOCKED   0x2000
#define F_HOVER    0x8000
#define g_objFindResult       RE_ARRAY(0x00659680, char)   // text about the last obj_ObjectFind: the name not found, or the string below
#define k_strFoundObject      RE_ARRAY(0x0060E800, char)   // "FOUND OBJECT!!!"
#define k_strUnfoundObjectFmt RE_ARRAY(0x0060E810, char)   // "(object.c::obj_ObjectFind) -- Unfound object: %s"

typedef void(__cdecl * ObjSlotFn)(FettObject *);

// 004ef02a: script native obj_ObjectFind(name). The result text (0x659680) reads FOUND OBJECT... or the
// searched name; with the debug flag (0x659998) an "Unfound object" message is logged.
FettObject *__cdecl obj_ObjectFind(const char *name)
{
    for (FettObject *o = OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o)) {
        if (strcmp(name, o->name) == 0) {
            Crt_Strcpy(g_objFindResult, k_strFoundObject);
            return o;
        }
    }
    if (g_objLastSetNull != NULL)
        Insane_ErrorPrintf(k_strUnfoundObjectFmt, name);
    Crt_Strcpy(g_objFindResult, name);
    return 0;
}
RE_HOOK(0x004EF02A, obj_ObjectFind);

// 004edbc1: disables and relayouts every selected object.
void __cdecl FettObject_RelayoutSelected(void)
{
    for (FettObject *o = OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o)) {
        if (o->flags & F_SELECTED) {
            o->flags |= F_DISABLED;
            o->flags |= 1;
            FettObject_Relayout(o, 0, 1, 1);
        }
    }
}
RE_HOOK(0x004EDBC1, FettObject_RelayoutSelected);

// 004edd60: toggles the lock flag of every selected object.
void __cdecl FettObject_ToggleSelectedLock(void)
{
    for (FettObject *o = OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o)) {
        if (o->flags & F_SELECTED) {
            o->flags ^= F_LOCKED;
            o->laidOut = 0;
        }
    }
}
RE_HOOK(0x004EDD60, FettObject_ToggleSelectedLock);

// 004eddc3: clears the disabled flag of every object.
void __cdecl FettObject_EnableAll(void)
{
    for (FettObject *o = OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o)) {
        o->flags &= ~(u32)F_DISABLED;
        o->laidOut = 0;
    }
}
RE_HOOK(0x004EDDC3, FettObject_EnableAll);

// 004ede13: same for the selected objects only.
void __cdecl FettObject_EnableSelected(void)
{
    for (FettObject *o = OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o)) {
        if (o->flags & F_SELECTED) {
            o->flags &= ~(u32)F_DISABLED;
            o->laidOut = 0;
        }
    }
}
RE_HOOK(0x004EDE13, FettObject_EnableSelected);

// 004ef0c7 / 004ef118 / 004ef545 / 004ef596: run class slot 11 (EditText), 12 (EditProperties), 13, 14
// on every selected object.
#define CALL_SELECTED(NAME, SLOT)                                                       \
    void __cdecl NAME(void)                                                              \
    {                                                                                    \
        for (FettObject *o = OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o)) {                 \
            if (o->flags & F_SELECTED)                                                   \
                ((ObjSlotFn)((void **)o->vtbl)[SLOT])(o);                               \
        }                                                                                \
    }
CALL_SELECTED(FettObject_EditTextSelected, 11)
RE_HOOK(0x004EF0C7, FettObject_EditTextSelected);
CALL_SELECTED(FettObject_EditPropertiesSelected, 12)
RE_HOOK(0x004EF118, FettObject_EditPropertiesSelected);
CALL_SELECTED(FettObject_Slot13Selected, 13)
RE_HOOK(0x004EF545, FettObject_Slot13Selected);
CALL_SELECTED(FettObject_Slot14Selected, 14)
RE_HOOK(0x004EF596, FettObject_Slot14Selected);

// 004f11a4: sets or clears the 0x8000 (hover) flag of every selected object.
void __cdecl FettObject_SetHoverFlags(s32 on)
{
    for (FettObject *o = OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o)) {
        if (o->flags & F_SELECTED) {
            if (on == 0)
                o->flags &= ~(u32)F_HOVER;
            else
                o->flags |= F_HOVER;
        }
    }
}
RE_HOOK(0x004F11A4, FettObject_SetHoverFlags);

// 004ef4c9: destroys every selected object (the walk restarts after each, Destroy unlinks), then
// clears the cache word of the survivors, walking backwards.
void __cdecl FettObject_DestroySelected(void)
{
    FettObject *o = OBJ_FIRST;
    while (o != OBJ_END) {
        if (o->flags & F_SELECTED) {
            FettObject_Destroy(o);
            o = (FettObject *)OBJ_HEAD;
        }
        o = OBJ_NEXT(o);
    }
    for (LecNode *n = OBJ_TAIL->pred; n != OBJ_HEAD; n = n->pred)
        ((FettObject *)n)->laidOut = 0;
}
RE_HOOK(0x004EF4C9, FettObject_DestroySelected);

// 004ef6db: the (index+1)-th object that is selected (selected != 0) or not selected (selected == 0).
FettObject *__cdecl FettObject_NthBySelection(s32 index, s32 selected)
{
    s32 n = 0;
    FettObject *o = OBJ_FIRST;
    while (o != OBJ_END) {
        bool match = (selected == 0) == ((o->flags & F_SELECTED) == 0);
        if (match) {
            n++;
            if (n > index)
                break;
        }
        o = OBJ_NEXT(o);
    }
    return o == OBJ_END ? 0 : o;
}
RE_HOOK(0x004EF6DB, FettObject_NthBySelection);
