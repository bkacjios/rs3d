// INSANE clami interpreter: expression operators, error texts and the statement lexer/compiler.
// 0051927d..0051c12c (the funcmap puts them in FILE/?stdfile.c; they follow Symbol.c and are
// called from the interpreter at 00512fd0). Original file name unknown: provisional "Exec.cpp".
//
// Every lexer function reads either script source text or the pretokenized ("compiled") stream.
// A pretokenized item starts with '$' and a letter; while compiling (g_clamiCompiling) the source
// readers append the same items to g_clamiCompileOut:
//   $j<b><s32 rel>..  jump (9 bytes; offset relative to the '$')   $s<k>\n  keyword/statement
//   $y<class><len><name>  identifier                                $d<k>    declaration end
//   $f<u16 index>     native function                               $k<s32>.. constant (8 bytes)
//   $q<u16 len><chars>\0  string                                    $i<k>    operand prefix
//   $o<op>            operator                                      $t<k>    terminator
//   $p\n              skipped function body
// Errors are the CLAMI_ERR_* values 0xffffff12..0xffffff38 (texts in Clami_ReportError).

#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/clami/script.h"

enum {
    ERR_NOSPACE = (s32)0xffffff12, ERR_PTREXPECTED = (s32)0xffffff13, ERR_BADCOND = (s32)0xffffff14,
    ERR_INDEX = (s32)0xffffff15, ERR_ADDRESSOF = (s32)0xffffff17, ERR_DIVZERO = (s32)0xffffff18,
    ERR_ASSIGNEXPR = (s32)0xffffff1a, ERR_SEMICOLON = (s32)0xffffff1c, ERR_SYMBOL = (s32)0xffffff1d,
    ERR_OPENPAREN = (s32)0xffffff23, ERR_UNKNOWNVAR = (s32)0xffffff26, ERR_QUOTE = (s32)0xffffff29,
    ERR_BADOPERATOR = (s32)0xffffff31, ERR_BADOPERAND = (s32)0xffffff33, ERR_EOF = (s32)0xffffff36,
    ERR_SYNTAX = (s32)0xffffff37
};

RE_VAR(0x006B4958, ClamiFunction *, g_clamiFunctions);
RE_VAR(0x006B495C, ClamiConstant *, g_clamiConstants);
RE_VAR_DEF(0x006B495C, 0x4, ClamiConstant *, g_clamiConstants);
RE_VAR(0x006B4960, char *, g_clamiCompileOut);
RE_VAR_DEF(0x006B4960, 0x4, char *, g_clamiCompileOut);
RE_VAR(0x006B4964, s32 *, g_clamiCompilePos);
RE_VAR_DEF(0x006B4964, 0x4, s32 *, g_clamiCompilePos);
#define g_clamiCompileMax    RE_GLOBAL(0x006b4968, s32)
RE_VAR(0x006B4970, ClamiSymtabVtbl *, g_clamiSymtab);
#define g_clamiCompiling     RE_GLOBAL(0x006b4974, s32)
#define g_clamiFunctionCount RE_GLOBAL(0x006b4978, s32)
#define g_clamiConstantCount RE_GLOBAL(0x006b497c, s32)
#define g_clamiCompileMark   RE_GLOBAL(0x006b4954, s32)
#define g_clamiTypeSize      RE_ARRAY(0x00633b10, u8)
RE_VAR(0x00633B20, ClamiKeyword[28], g_clamiKeywords);

RE_FUNC(0x00550950, void, __cdecl, Insane_ErrorPrintf, (const char *fmt, ...));
RE_FUNC(0x005A24A0, int, __cdecl, crt_sscanf, (const char *s, const char *fmt, ...));

// ---- compile output helpers (each checks the room first, as the original) ----------------
#define EMIT_U8(b) do { \
        if (g_clamiCompileMax < *g_clamiCompilePos + 1) return ERR_NOSPACE; \
        g_clamiCompileOut[*g_clamiCompilePos] = (char)(b); *g_clamiCompilePos += 1; } while (0)
#define EMIT_U16(v) do { \
        if (g_clamiCompileMax < *g_clamiCompilePos + 2) return ERR_NOSPACE; \
        *(s16 *)(g_clamiCompileOut + *g_clamiCompilePos) = (s16)(v); *g_clamiCompilePos += 2; } while (0)
// 32-bit values occupy 6 bytes in the stream (2 unused bytes follow).
#define EMIT_S32_PAD(v) do { \
        if (g_clamiCompileMax < *g_clamiCompilePos + 4) return ERR_NOSPACE; \
        *(s32 *)(g_clamiCompileOut + *g_clamiCompilePos) = (s32)(v); *g_clamiCompilePos += 6; } while (0)

static inline bool IsIdentChar(u8 c)
{
    return (c > 0x60 && c < 0x7b) || (c > 0x40 && c < 0x5b) || (c > 0x2f && c < 0x3a) || c == '_';
}

// @ 0x0051927d  Clami_EvalOperator
// Applies ops[opIndex] of the current frame to operands lhs/rhs. Operator ids (Clami_ReadOperator):
// 1 ! 2 ~ 3 neg 4 address-of 5 * 6 / 7 % 8 + 9 - 10 << 11 >> 12 < 13 <= 14 > 15 >= 16 == 17 !=
// 18 & 19 ^ 20 | 21 && 22 || 23 : 24 ? 25 = and 0x1e+op compound assignment (*= ... |=).
// Quirk: for operators without a case the result is an uninitialized local (RE_FIXES: 0).
s32 __cdecl Clami_EvalOperator(ClamiExec *ex, s32 lhs, s32 rhs, s32 opIndex, u32 *out)
{
    ClamiExprFrame *fr = &ex->frame[ex->depth];
    u32 a = (u32)fr->operands[lhs].value;
    u32 b = (u32)fr->operands[rhs].value;
    s32 op = fr->ops[opIndex];
    u8 shift = (u8)b;
#ifdef RE_FIXES
    u32 r = 0;
#else
    u32 r;
#endif
    s32 type, count;

    if (op < 0x1e && op != 0x19) {
        if (op == 4) { // &var or &var[i]
            ClamiOperand *o = &fr->operands[rhs];
            if (o->nameOff < 0)
                return ERR_ADDRESSOF;
            u32 *var = (u32 *)g_clamiSymtab->FindN(ex->native.locals, ex->base + o->nameOff, &type, &count, o->nameLen);
            if (var == 0)
                return ERR_UNKNOWNVAR;
            s32 idx = o->index < 0 ? 0 : o->index;
            if (count < 2) {
                if (o->index < 0) {
                    *out = (u32)Clami_ValueOfPointer(var);
                } else { // pointer variable: pointer arithmetic on its value
                    switch (type) {
                    case CLAMI_PCHAR:  *out = *var + idx; break;
                    case CLAMI_PSHORT: *out = *var + idx * 2; break;
                    case CLAMI_PLONG:  *out = *var + idx * 4; break;
                    case CLAMI_PINT:   *out = *var + idx * 4; break;
                    default: return ERR_PTREXPECTED;
                    }
                }
            } else {
                if (count <= idx)
                    return ERR_INDEX;
                *out = (u32)Clami_ValueOfPointer(var) + idx * g_clamiTypeSize[type];
            }
            return 0;
        }
        if (op == 0x17) { // c ? x : y  (operands lhs-1, lhs, rhs)
            if (opIndex < 1 || lhs < 1 || fr->ops[opIndex - 1] != 0x18)
                return ERR_BADCOND;
            if (fr->operands[lhs - 1].value != 0)
                b = a;
            *out = b;
            return 0;
        }
    } else {
        // Assignment to the variable named by the lhs operand.
        ClamiOperand *o = &fr->operands[lhs];
        if (o->nameOff < 0)
            return ERR_ASSIGNEXPR;
        u32 *var = (u32 *)g_clamiSymtab->FindN(ex->native.locals, ex->base + o->nameOff, &type, &count, o->nameLen);
        if (var == 0)
            return ERR_UNKNOWNVAR;
        bool noIndex = o->index < 0;
        bool isArray = count > 1;
        s32 idx = noIndex ? 0 : o->index;
        if (op > 0x1d)
            op -= 0x1e;
        a = (u32)g_clamiSymtab->GetValue(var, idx);
        if ((op == 6 || op == 7) && b == 0)
            return ERR_DIVZERO;
        switch (op) {
        case 5:    r = a * b; break;
        case 6:    r = (u32)((s32)a / (s32)b); break;
        case 7:    r = (u32)((s32)a % (s32)b); break;
        case 8:    r = a + b; break;
        case 9:    r = a - b; break;
        case 10:   r = a << (shift & 0x1f); break;
        case 11:   r = (u32)((s32)a >> (shift & 0x1f)); break;
        case 0x12: r = a & b; break;
        case 0x13: r = a ^ b; break;
        case 0x14: r = a | b; break;
        case 0x19: r = b; break;
        }
        if (isArray && noIndex)
            return ERR_PTREXPECTED;
        if (isArray || noIndex) {
            if (g_clamiSymtab->SetValue(var, idx, (s32)r) != 0)
                return -2;
        } else { // p[i] = x through a pointer variable
            switch (type) {
            case CLAMI_PCHAR:  *(u8 *)Clami_PointerOfValue(*var + idx) = (u8)r; break;
            case CLAMI_PSHORT: *(u16 *)Clami_PointerOfValue(*var + idx * 2) = (u16)r; break;
            case CLAMI_PLONG:  *(u32 *)Clami_PointerOfValue(*var + idx * 4) = r; break;
            case CLAMI_PINT:   *(u32 *)Clami_PointerOfValue(*var + idx * 4) = r; break;
            }
        }
    }

    switch (op) {
    case 1:    r = b == 0; break;
    case 2:    r = ~b; break;
    case 3:    r = (u32)-(s32)b; break;
    case 5:    r = a * b; break;
    case 6:    r = (u32)((s32)a / (s32)b); break; // quirk: no zero check outside assignments
    case 7:    r = (u32)((s32)a % (s32)b); break;
    case 8:    r = a + b; break;
    case 9:    r = a - b; break;
    case 10:   r = a << (shift & 0x1f); break;
    case 11:   r = (u32)((s32)a >> (shift & 0x1f)); break;
    case 0xc:  r = (s32)a < (s32)b; break;
    case 0xd:  r = (s32)a <= (s32)b; break;
    case 0xe:  r = (s32)b < (s32)a; break;
    case 0xf:  r = (s32)b <= (s32)a; break;
    case 0x10: r = a == b; break;
    case 0x11: r = a != b; break;
    case 0x12: r = a & b; break;
    case 0x13: r = a ^ b; break;
    case 0x14: r = a | b; break;
    case 0x15: r = (a != 0 && b != 0); break;
    case 0x16: r = (a != 0 || b != 0); break;
    case 0x18: r = b; break;
    }
    *out = r;
    return 0;
}
RE_HOOK(0x0051927D, Clami_EvalOperator);

// @ 0x00519aea  Clami_ReportError
// The message goes through Insane_ErrorPrintf (as format string). Returns err.
s32 __cdecl Clami_ReportError(s32 err)
{
    const char *s = 0;
    switch ((u32)err) {
    case 0xffffff12: s = "Not enough Space to compile script."; break;
    case 0xffffff13: s = "Pointer variable expected."; break;
    case 0xffffff14: s = "Malformed conditional expression."; break;
    case 0xffffff15: s = "Array Index out of bounds."; break;
    case 0xffffff17: s = "Can only return address of variable."; break;
    case 0xffffff18: s = "Attempted divide-by-zero."; break;
    case 0xffffff1a: s = "Cannot assign a value to an expression."; break;
    case 0xffffff1b: s = "Received wrong number of parameters."; break;
    case 0xffffff1c: s = "Syntax Error. ';' expected."; break;
    case 0xffffff1d: s = "Syntax Error. Symbol Name expected."; break;
    case 0xffffff1e: s = "Syntax Error. Variable type expected."; break;
    case 0xffffff20: s = "Syntax Error. ']' expected."; break;
    case 0xffffff21: s = "Syntax Error. '}' expected."; break;
    case 0xffffff22: s = "Syntax Error. ')' expected."; break;
    case 0xffffff23: s = "Syntax Error. '(' expected."; break;
    case 0xffffff24: s = "Missing 'while' keyword."; break;
    case 0xffffff26: s = "Variable Unknown."; break;
    case 0xffffff27: s = "Function Unknown."; break;
    case 0xffffff28: s = "Expression is not static."; break;
    case 0xffffff29: s = "Missing '\"' quote."; break;
    case 0xffffff2d: s = "Unexpected 'else' found."; break;
    case 0xffffff2e: s = "Unexpected '}' found. Mismatched braces."; break;
    case 0xffffff2f: s = "Unexpected ')' found. Mismatched parentheses."; break;
    case 0xffffff30: s = "Operator stack overflow evaluating expression."; break;
    case 0xffffff31: s = "Illegal operator found evaluating expression."; break;
    case 0xffffff32: s = "Operand stack overflow evaluating expression."; break;
    case 0xffffff33: s = "Illegal operand found evaluating expression."; break;
    case 0xffffff35: s = "Nesting stack overflow."; break;
    case 0xffffff36: s = "Unexpected end of file."; break;
    case 0xffffff37: s = "Syntax error."; break;
    case 0xffffff38: s = "Out of Memory. Space Alloc Failed."; break;
    }
    if (s != 0)
        Insane_ErrorPrintf(s);
    return err;
}
RE_HOOK(0x00519AEA, Clami_ReportError);

// @ 0x00519dc8  Clami_EmitJumpPlaceholder
// Compiling: remembers the output position in the current nest entry and writes "$j" 0 <0>.
s32 __cdecl Clami_EmitJumpPlaceholder(ClamiExec *ex)
{
    if (g_clamiCompiling != 0) {
        ex->nest[ex->depth].jumpPatch = (s16)*g_clamiCompilePos;
        EMIT_U8('$');
        EMIT_U8('j');
        EMIT_U8(0);
        EMIT_S32_PAD(0);
    }
    return 0;
}
RE_HOOK(0x00519DC8, Clami_EmitJumpPlaceholder);

// @ 0x00519ef7  Clami_PatchJump
// Rewrites the placeholder of the current nest entry: "$j" <token> <distance to here>.
s32 __cdecl Clami_PatchJump(ClamiExec *ex)
{
    if (g_clamiCompiling != 0) {
        s32 here = *g_clamiCompilePos;
        s32 at = ex->nest[ex->depth].jumpPatch;
        *g_clamiCompilePos = at;
        EMIT_U8('$');
        EMIT_U8('j');
        EMIT_U8(ex->token);
        EMIT_S32_PAD(here - at);
        *g_clamiCompilePos = here;
    }
    return 0;
}
RE_HOOK(0x00519EF7, Clami_PatchJump);

s32 __cdecl Clami_SkipWhitespace(ClamiExec *ex);

// @ 0x0051a05b  Clami_SkipFunctionBody
// Skips to the '{' and over the brace-balanced body; returns its offset/length. Pretokenized: 1.
// (Ghidra shows __thiscall because of a stray ECX; the arguments are on the stack.)
s32 __cdecl Clami_SkipFunctionBody(ClamiExec *ex, s32 *bodyStart, s32 *bodyLen)
{
    if (ex->pc >= ex->end)
        return ERR_EOF;
    if (*ex->pc == '$') {
        ex->pc += 3;
        return 1;
    }
    *bodyStart = (s32)(ex->pc - ex->base);
    char c;
    do {
        if (Clami_SkipWhitespace(ex) != 0)
            return ERR_EOF;
        c = *ex->pc++;
    } while (c != '{');
    for (s32 depth = 1; depth != 0; ex->pc++) {
        if (Clami_SkipWhitespace(ex) != 0)
            return ERR_EOF;
        if (*ex->pc == '{')
            depth++;
        else if (*ex->pc == '}')
            depth--;
    }
    *bodyLen = (s32)(ex->pc - ex->base) - *bodyStart;
    if (g_clamiCompiling != 0) {
        EMIT_U8('$');
        EMIT_U8('p');
        EMIT_U8('\n');
    }
    return 0;
}
RE_HOOK(0x0051A05B, Clami_SkipFunctionBody);

// @ 0x0051a229  Clami_SkipWhitespace
// Skips bytes <= ' ', /* */ and // comments. 0 ok, -1 end of text, -2 unterminated /*,
// -3 // comment running to the end.
s32 __cdecl Clami_SkipWhitespace(ClamiExec *ex)
{
    for (;;) {
        while (ex->pc < ex->end && (u8)*ex->pc < 0x21)
            ex->pc++;
        if (ex->pc >= ex->end)
            return -1;
        if (ex->pc[0] == '/' && ex->pc[1] == '*') {
            ex->pc += 2;
            while (ex->pc < ex->end && (ex->pc[0] != '*' || ex->pc[1] != '/'))
                ex->pc++;
            if (ex->pc >= ex->end)
                return -2;
            ex->pc += 2;
            continue;
        }
        if (ex->pc[0] != '/' || ex->pc[1] != '/')
            return 0;
        ex->pc += 2;
        while (ex->pc < ex->end && *ex->pc != '\n' && *ex->pc != '\r' && *ex->pc != '\0')
            ex->pc++;
        if (ex->pc >= ex->end)
            return -3;
        ex->pc++;
    }
}
RE_HOOK(0x0051A229, Clami_SkipWhitespace);

s32 __cdecl Clami_ReadJumpToken(ClamiExec *ex, s32 peek);

// @ 0x0051a398  Clami_ReadKeyword
// Statement start: keyword 0..27 (g_clamiKeywords; 0..2 must be followed by '(', 3..4 by ';'),
// 0x1c '{', 0x1d '}', 0x21 ')', 0x1f anything else (expression), 0x22 a taken jump token.
// peek: do not consume (and do not emit).
s32 __cdecl Clami_ReadKeyword(ClamiExec *ex, s32 peek)
{
    if (ex->pc >= ex->end)
        return ERR_EOF;
    if (*ex->pc == '$') {
        if (Clami_ReadJumpToken(ex, peek) != 0)
            return 0x22;
        s32 k = (u8)ex->pc[2];
        if (peek == 0)
            ex->pc += 4;
        return k;
    }
    if (Clami_SkipWhitespace(ex) != 0)
        return ERR_EOF;

    char *start = ex->pc;
    s32 k;
    if (*ex->pc == '{') {
        ex->pc++;
        k = 0x1c;
    } else if (*ex->pc == '}') {
        ex->pc++;
        k = 0x1d;
    } else if (*ex->pc == ')') {
        ex->pc++;
        k = 0x21;
    } else {
        k = 0x1f;
        for (s32 i = 0; i < 0x1c; i++) {
            const ClamiKeyword *kw = &g_clamiKeywords[i];
            if (strncmp(ex->pc, kw->text, kw->len) != 0 || IsIdentChar((u8)ex->pc[kw->len]))
                continue;
            ex->pc += kw->len;
            if (i <= 2) {
                if (Clami_SkipWhitespace(ex) != 0)
                    return ERR_EOF;
                if (*ex->pc++ != '(')
                    return ERR_OPENPAREN;
            } else if (i <= 4) {
                if (Clami_SkipWhitespace(ex) != 0)
                    return ERR_EOF;
                if (*ex->pc++ != ';')
                    return ERR_SEMICOLON;
            }
            k = i;
            break;
        }
    }
    if (g_clamiCompiling != 0 && peek == 0) {
        EMIT_U8('$');
        EMIT_U8('s');
        EMIT_U8(k);
        EMIT_U8('\n');
    }
    if (peek != 0)
        ex->pc = start;
    return k;
}
RE_HOOK(0x0051A398, Clami_ReadKeyword);

// @ 0x0051a7b2  Clami_ReadJumpToken
// A "$j" token: when the current nest entry skips (false branch), returns its byte and (unless
// peek) jumps by its offset; otherwise steps over it (unless peek) and returns 0.
s32 __cdecl Clami_ReadJumpToken(ClamiExec *ex, s32 peek)
{
    if (ex->pc + 1 < ex->end && ex->pc[0] == '$' && ex->pc[1] == 'j') {
        if (ex->nest[ex->depth].skip != 0) {
            u8 b = (u8)ex->pc[2];
            if (peek == 0)
                ex->pc += *(s32 *)(ex->pc + 3);
            return b;
        }
        if (peek == 0)
            ex->pc += 9;
    }
    return 0;
}
RE_HOOK(0x0051A7B2, Clami_ReadJumpToken);

// @ 0x0051a841  Clami_ReadIdentifier
// Reads a name and classifies the next character: 1 ';' 2 '=' 3 '[' 4 '(' 5 ',' 6 ')' 7 ']'
// 8 other (not consumed). Emits "$y" <class> <len> <name>.
s32 __cdecl Clami_ReadIdentifier(ClamiExec *ex, s32 *nameOff, u32 *nameLen)
{
    if (ex->pc >= ex->end)
        return ERR_EOF;
    if (*ex->pc == '$') {
        s32 cls = (u8)ex->pc[2];
        *nameLen = (u8)ex->pc[3];
        *nameOff = (s32)(ex->pc - ex->base) + 4;
        ex->pc += 4 + *nameLen;
        return cls;
    }
    if (Clami_SkipWhitespace(ex) != 0)
        return ERR_EOF;
    *nameOff = (s32)(ex->pc - ex->base);
    while (ex->pc < ex->end && IsIdentChar((u8)*ex->pc))
        ex->pc++;
    *nameLen = (u32)((ex->pc - ex->base) - *nameOff);
    if (*nameLen == 0)
        return ERR_SYMBOL;

    s32 cls;
    if (Clami_SkipWhitespace(ex) == 0) {
        switch (*ex->pc++) {
        case '(': cls = 4; break;
        case ')': cls = 6; break;
        case ',': cls = 5; break;
        case ';': cls = 1; break;
        case '=': cls = 2; break;
        case '[': cls = 3; break;
        case ']': cls = 7; break;
        default:  ex->pc--; cls = 8; break;
        }
    } else {
        cls = 8;
    }
    if (g_clamiCompiling != 0) {
        EMIT_U8('$');
        EMIT_U8('y');
        EMIT_U8(cls);
        EMIT_U8(*nameLen);
        if (g_clamiCompileMax < (s32)(*g_clamiCompilePos + *nameLen))
            return ERR_NOSPACE;
        memcpy(g_clamiCompileOut + *g_clamiCompilePos, ex->base + *nameOff, *nameLen);
        *g_clamiCompilePos += *nameLen;
    }
    return cls;
}
RE_HOOK(0x0051A841, Clami_ReadIdentifier);

// @ 0x0051abfe  Clami_ReadDeclEnd
// After a declared name: 1 ';' 2 ',' 3 "= {" 4 "= \"" (quote not consumed), 5 other (not consumed).
s32 __cdecl Clami_ReadDeclEnd(ClamiExec *ex)
{
    char *saved = ex->pc;
    s32 k = 5;
    if (ex->pc >= ex->end)
        return ERR_EOF;
    if (*ex->pc == '$') {
        k = (u8)ex->pc[2];
        ex->pc += 3;
        return k;
    }
    if (Clami_SkipWhitespace(ex) != 0)
        return ERR_EOF;
    char c = *ex->pc++;
    if (c == ',') {
        k = 2;
    } else if (c == ';') {
        k = 1;
    } else {
        bool done = false;
        if (c == '=') {
            if (Clami_SkipWhitespace(ex) != 0)
                return ERR_EOF;
            if (*ex->pc == '{') {
                ex->pc++;
                k = 3;
                done = true;
            } else if (*ex->pc == '"') {
                k = 4;
                done = true;
            } else {
                ex->pc++;
            }
        }
        if (!done)
            ex->pc = saved;
    }
    if (g_clamiCompiling != 0) {
        EMIT_U8('$');
        EMIT_U8('d');
        EMIT_U8(k);
    }
    return k;
}
RE_HOOK(0x0051ABFE, Clami_ReadDeclEnd);

// @ 0x0051adf5  Clami_ReadOperand
// Returns 1 '(' 2 variable (name in *value/*len) 3 native function (*value = index) 4 constant
// (*value) 5 variable 6 array 'name[' 7 string (offset/length) 8 pretokenized string
// 9 '!' 10 '~' 11 '-' 12 '&' (these four not consumed) 13 '--' 14 '++'.
// Quirk: identifiers that are neither functions nor constants return 2 when followed by '(' and
// 5 otherwise (5 = plain variable).
s32 __cdecl Clami_ReadOperand(ClamiExec *ex, u32 *value, u32 *len)
{
    bool pretok = false;
    s32 k;
    if (ex->pc >= ex->end)
        return ERR_EOF;

    if (*ex->pc == '$') {
        pretok = true;
        switch (ex->pc[1]) {
        case 'f':
            *value = *(u16 *)(ex->pc + 2);
            ex->pc += 4;
            return 3;
        case 'i':
            k = (u8)ex->pc[2];
            ex->pc += 3;
            return k;
        case 'k':
            *value = *(u32 *)(ex->pc + 2);
            ex->pc += 8;
            return 4;
        case 'q':
            *len = *(u16 *)(ex->pc + 2);
            *value = (u32)(ex->pc - ex->base) + 4;
            ex->pc += 5 + *len;
            return 8;
        }
        goto identifier;
    }

    if (Clami_SkipWhitespace(ex) != 0)
        return ERR_EOF;
    {
        char *p = ex->pc;
        if (p[0] == '-' && p[1] == '-') {
            ex->pc += 2;
            k = 0xd;
        } else if (p[0] == '+' && p[1] == '+') {
            ex->pc += 2;
            k = 0xe;
        } else if (p[0] == '(') {
            ex->pc++;
            k = 1;
        } else if (p[0] == '~') {
            k = 10;
        } else if (p[0] == '!') {
            k = 9;
        } else if (p[0] == '-') {
            k = 0xb;
        } else if (p[0] == '&') {
            k = 0xc;
        } else {
            goto literal;
        }
        if (g_clamiCompiling != 0) {
            EMIT_U8('$');
            EMIT_U8('i');
            EMIT_U8(k);
        }
        return k;
    }

literal:
    if ((u8)*ex->pc >= '0' && (u8)*ex->pc <= '9') {
        s32 v;
        char *start;
        if (ex->pc[0] == '0' && ex->pc[1] == 'x') {
            ex->pc += 2;
            start = ex->pc;
            while (ex->pc < ex->end && (((u8)*ex->pc > 0x2f && (u8)*ex->pc < 0x3a) ||
                                        ((u8)*ex->pc > 0x60 && (u8)*ex->pc < 0x67) ||
                                        ((u8)*ex->pc > 0x40 && (u8)*ex->pc < 0x47)))
                ex->pc++;
            if (ex->pc == start)
                return ERR_BADOPERAND;
            crt_sscanf(start, "%lx", &v);
        } else if (ex->pc[0] == '0' && (u8)ex->pc[1] > 0x2f && (u8)ex->pc[1] < 0x3a) {
            start = ex->pc;
            while (ex->pc < ex->end && (u8)*ex->pc > 0x2f && (u8)*ex->pc < 0x38)
                ex->pc++;
            if (ex->pc == start)
                return ERR_BADOPERAND;
            crt_sscanf(start, "%lo", &v);
        } else {
            start = ex->pc;
            while (ex->pc < ex->end && (u8)*ex->pc > 0x2f && (u8)*ex->pc < 0x3a)
                ex->pc++;
            if (ex->pc == start)
                return ERR_BADOPERAND;
            crt_sscanf(start, "%ld", &v);
        }
        *value = (u32)v;
        goto emit_constant;
    }

    if (*ex->pc == '\'') {
        char *p = ex->pc;
        if (p[2] == '\'') {
            *value = (u8)p[1];
            ex->pc += 3;
        } else if (p[1] == '\\' && p[3] == '\'') {
            switch (p[2]) {
            case '\\': *value = 0x5c; break;
            case 'n':  *value = 10; break;
            case 'r':  *value = 0xd; break;
            case 't':  *value = 9; break;
            default:   return ERR_SYNTAX;
            }
            ex->pc += 4;
        } else if (p[1] == '\\' && p[5] == '\'' && (u8)p[2] >= '0' && (u8)p[2] <= '2') {
            *value = ((u8)p[2] - 0x30) * 0x40 | ((u32)(u8)p[3] * 8 - 0x180) | ((u8)p[4] - 0x30);
            ex->pc += 6;
        } else {
            goto identifier;
        }
        goto emit_constant;
    }

    if (*ex->pc == '"') {
        ex->pc++;
        *value = (u32)(ex->pc - ex->base);
        while (ex->pc < ex->end && *ex->pc != '\0' && *ex->pc != '"')
            ex->pc++;
        if (*ex->pc != '"')
            return ERR_QUOTE;
        *len = (u32)(ex->pc - (ex->base + *value));
        ex->pc++;
        if (g_clamiCompiling != 0) {
            // "$q" <u16 length after escapes> <chars> 0; the length is patched after the copy.
            EMIT_U8('$');
            EMIT_U8('q');
            s32 lenAt = *g_clamiCompilePos;
            EMIT_U16(*len);
            s16 removed = 0;
            const char *s = ex->base + *value;
            for (s32 i = 0; i < (s32)*len; i++) {
                u8 c = (u8)s[i];
                if (c == '\\' && i < (s32)(*len - 1)) {
                    switch (s[i + 1]) {
                    case '0': case '1': case '2':
                        if (i < (s32)(*len - 3)) { // \ooo octal (byte arithmetic as the original)
                            c = (u8)(s[i + 1] * 0x40) | (u8)(s[i + 2] * 8 + 0x80) | (u8)(s[i + 3] - 0x30);
                            removed += 3;
                            i += 3;
                        }
                        break;
                    case '\\': i++; removed++; break;
                    case 'n':  i++; removed++; c = 10; break;
                    case 'r':  i++; removed++; c = 0xd; break;
                    case 't':  i++; removed++; c = 9; break;
                    }
                }
                EMIT_U8(c);
            }
            s32 endPos = *g_clamiCompilePos;
            *g_clamiCompilePos = lenAt;
            EMIT_U16((s16)*len - removed);
            *g_clamiCompilePos = endPos;
            EMIT_U8(0);
        }
        return 7;
    }

identifier:
    if (g_clamiCompiling != 0)
        g_clamiCompileMark = *g_clamiCompilePos;
    k = Clami_ReadIdentifier(ex, (s32 *)value, len);
    if (k < 0)
        return k;
    if (k == 4) { // name( : native function?
        if (!pretok) {
            for (s32 i = 0; i < g_clamiFunctionCount; i++) {
                const char *fn = g_clamiFunctions[i].name;
                if (strncmp(fn, ex->base + *value, *len) == 0 && *len == strlen(fn)) {
                    *value = (u32)i;
                    if (g_clamiCompiling != 0)
                        *g_clamiCompilePos = g_clamiCompileMark; // replace the "$y" item
                    if (g_clamiCompiling != 0) {
                        EMIT_U8('$');
                        EMIT_U8('f');
                        EMIT_U16(*value);
                    }
                    return 3;
                }
            }
        }
        return 2;
    }
    if (k == 3)
        return 6;
    ex->pc = ex->base + *value + *len; // give back the character after the name
    if (!pretok) {
        for (s32 i = 0; i < g_clamiConstantCount; i++) {
            const char *cn = g_clamiConstants[i].name;
            if (*len == strlen(cn) && strncmp(ex->base + *value, cn, *len) == 0) {
                *value = (u32)g_clamiConstants[i].value;
                if (g_clamiCompiling != 0)
                    *g_clamiCompilePos = g_clamiCompileMark;
                goto emit_constant;
            }
        }
    }
    return 5;

emit_constant:
    if (g_clamiCompiling != 0) {
        EMIT_U8('$');
        EMIT_U8('k');
        EMIT_S32_PAD(*value);
    }
    return 4;
}
RE_HOOK(0x0051ADF5, Clami_ReadOperand);

// @ 0x0051bc84  Clami_ReadOperator
// Operator ids as in Clami_EvalOperator; binary arithmetic/bitwise ops followed by '=' become
// op + 0x1e (compound assignment). unary: '&' is address-of (4) and '-' negation (3).
s32 __cdecl Clami_ReadOperator(ClamiExec *ex, s32 unary)
{
    if (ex->pc >= ex->end)
        return ERR_EOF;
    if (*ex->pc == '$') {
        s32 k = (u8)ex->pc[2];
        ex->pc += 3;
        return k;
    }
    if (Clami_SkipWhitespace(ex) != 0)
        return ERR_EOF;

    s32 op;
    bool compoundable = false;
    char c = *ex->pc++;
    switch (c) {
    case '!':
        if (*ex->pc == '=') { ex->pc++; op = 0x11; } else op = 1;
        break;
    case '%': op = 7; compoundable = true; break;
    case '&':
        if (*ex->pc == '&') { ex->pc++; op = 0x15; }
        else if (unary != 0) op = 4;
        else { op = 0x12; compoundable = true; }
        break;
    case ')': op = 0x1a; break;
    case '*': op = 5; compoundable = true; break;
    case '+':
        if (*ex->pc == '+') { ex->pc++; op = 0x1b; }
        else { op = 8; compoundable = true; }
        break;
    case '-':
        if (*ex->pc == '-') { ex->pc++; op = 0x1c; }
        else if (unary != 0) op = 3;
        else { op = 9; compoundable = true; }
        break;
    case '/': op = 6; compoundable = true; break;
    case ':': op = 0x17; break;
    case '<':
        if (*ex->pc == '=') { ex->pc++; op = 0xd; }
        else if (*ex->pc != '<') op = 0xc;
        else { ex->pc++; op = 10; compoundable = true; }
        break;
    case '=':
        if (*ex->pc == '=') { ex->pc++; op = 0x10; } else op = 0x19;
        break;
    case '>':
        if (*ex->pc == '=') { ex->pc++; op = 0xf; }
        else if (*ex->pc != '>') op = 0xe;
        else { ex->pc++; op = 0xb; compoundable = true; }
        break;
    case '?': op = 0x18; break;
    case '^': op = 0x13; compoundable = true; break;
    case '|':
        if (*ex->pc == '|') { ex->pc++; op = 0x16; }
        else { op = 0x14; compoundable = true; }
        break;
    case '~': op = 2; break;
    default:
        return ERR_BADOPERATOR;
    }
    if (compoundable && *ex->pc == '=') {
        ex->pc++;
        op += 0x1e;
    }
    if (g_clamiCompiling != 0) {
        EMIT_U8('$');
        EMIT_U8('o');
        EMIT_U8(op);
    }
    return op;
}
RE_HOOK(0x0051BC84, Clami_ReadOperator);

// @ 0x0051c12c  Clami_ReadTerminator
// 1 ')' (only when parenIsOperand == 0) 2 ',' 3 ';' 4 ']' 6 "};" 7 "}," 0 none (not consumed).
s32 __cdecl Clami_ReadTerminator(ClamiExec *ex, s32 parenIsOperand)
{
    if (ex->pc >= ex->end)
        return ERR_EOF;
    if (*ex->pc == '$') {
        s32 j = Clami_ReadJumpToken(ex, 0);
        if (j != 0)
            return j;
        s32 k = (u8)ex->pc[2];
        ex->pc += 3;
        return k;
    }
    if (Clami_SkipWhitespace(ex) != 0)
        return ERR_EOF;

    s32 k;
    switch (*ex->pc) {
    case ')':
        if (parenIsOperand == 0) {
            ex->pc++;
            k = 1;
            break;
        }
        k = 0;
        break;
    case ',': ex->pc++; k = 2; break;
    case ';': ex->pc++; k = 3; break;
    case ']': ex->pc++; k = 4; break;
    case '}':
        ex->pc++;
        if (Clami_SkipWhitespace(ex) != 0)
            return ERR_SEMICOLON;
        if (*ex->pc == ',') {
            ex->pc++;
            k = 7;
        } else {
            if (*ex->pc != ';')
                return ERR_SEMICOLON;
            ex->pc++;
            k = 6;
        }
        break;
    default:
        k = 0;
        break;
    }
    if (g_clamiCompiling != 0) {
        EMIT_U8('$');
        EMIT_U8('t');
        EMIT_U8(k);
    }
    return k;
}
RE_HOOK(0x0051C12C, Clami_ReadTerminator);

RE_VAR_DATA(0x00633B20, 0xe0, ClamiKeyword[28], g_clamiKeywords,
{
    {"for", 3}, {"if", 2}, {"while", 5}, {"break", 5}, {"continue", 8}, {"do", 2}, {"else", 4}, {"goto", 4},
    {"return", 6}, {"static", 6}, {"public", 6}, {"unsigned", 8}, {"signed", 6}, {"char", 4}, {"uchar", 5},
    {"short", 5}, {"ushort", 6}, {"long", 4}, {"ulong", 5}, {"int", 3}, {"uint", 4}, {"#define", 7}, {"string", 6},
    {"pchar", 5}, {"pshort", 6}, {"plong", 5}, {"pint", 4}, {"#proc", 5},
});
