// Symbol names for hand-written assembler in top-level / naked-function asm: RE_SYM(name) is the C
// symbol `name` as the assembler sees it (the target's user label prefix, "_" on i686-w64-mingw32, in front).
#pragma once
#define RE_STR_(x) #x
#define RE_STR(x) RE_STR_(x)
#define RE_SYM(name) RE_STR(__USER_LABEL_PREFIX__) #name
