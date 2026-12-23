// clami script types for DLL source. Mirror of types/73_script.h (Ghidra-only); keep both in sync.
#pragma once
#include "Libs/insane/source/insane.h"

/* INSANE "clami" C-like script language (Libs/insane/source/clami/Code.c, Symbol.c).
 * Modules: LECMODULE=insane_clami_script + SCRIPT=insane_clami (code blocks, threads, compiler,
 * interpreter) and LECMODULE=insane_clami_symtable + SYMTABLE=insane_clami (symbol tables).
 * See decomp/docs/insane_script.md. */

/* "FILE.io" service as used by clami (FILE=insane_stdfile table, 13 slots). */
typedef struct ClamiFileVtbl {
    void *(*Open)(const char *name, const char *mode);   /* +0x00 */
    void (*Close)(void *f);                              /* +0x04 */
    s32 (*Read)(void *f, void *buf, s32 len);            /* +0x08 */
    s32 (*Write)(void *f, const void *buf, s32 len);     /* +0x0c */
    s32 (*Tell)(void *f);                                /* +0x10 */
    void (*Seek)(void *f, s32 off, s32 whence);          /* +0x14 */
    void *fn18;                                          /* +0x18 */
    s32 (*Length)(void *f);                              /* +0x1c */
    char *(*Gets)(void *f, char *buf, s32 len);          /* +0x20 */
    void *fn24;                                          /* +0x24 */
    s32 (*Printf)(void *f, const char *fmt, ...);        /* +0x28 */
    s32 (*Getc)(void *f);                                /* +0x2c */
    s32 (*Putc)(void *f, s32 c);                         /* +0x30 */
} ClamiFileVtbl;

/* "VIRTHERC.debug" output service as used by clami (debug window). */
typedef struct ClamiDebugOut {
    void (*Locate)(s32 x, s32 y);                        /* +0x00 */
    void *fn04;                                          /* +0x04 */
    void *fn08;                                          /* +0x08 */
    void (*Printf)(const char *fmt, ...);                /* +0x0c */
    void (*Print)(const char *fmt, ...);                 /* +0x10 */
    void (*SetColor)(s32 a, s32 b, s32 color);           /* +0x14 */
    s32 (*GetColor)(s32 which);                          /* +0x18 */
    s32 (*MapColor)(s32 c);                              /* +0x1c */
} ClamiDebugOut;

/* ---------------- Symbol tables (Symbol.c, SYMTABLE=insane_clami) ---------------- */

/* Variable types (ClamiVariable.type); element size in g_symTypeSize. */
typedef enum ClamiVarType {
    CLAMI_CHAR = 0, CLAMI_UCHAR = 1, CLAMI_SHORT = 2, CLAMI_USHORT = 3,
    CLAMI_LONG = 4, CLAMI_ULONG = 5, CLAMI_INT = 6, CLAMI_UINT = 7,
    CLAMI_DEFINE = 8,   /* #define constant (long) */
    CLAMI_STRING = 9,   /* char * (to a $STRING_xxxxxxxx data variable) */
    CLAMI_PCHAR = 10, CLAMI_PSHORT = 11, CLAMI_PLONG = 12, CLAMI_PINT = 13,
    CLAMI_PROC = 14,    /* script function: data = code block index (+ 3 spare longs) */
    CLAMI_DATA = 15     /* raw bytes ($STRING_ literal pool: {hash, len, chars}) */
} ClamiVarType;

/* Variable record. API functions pass &data[0] ("variable pointer"); header is at -0x3c. */
typedef struct ClamiVariable {
    LecNode node;       /* +0x00 in ClamiSymTable.vars, most recently used first */
    char name[40];      /* +0x08 (NUL may spill into type for 40-char names) */
    s32 type;           /* +0x30 ClamiVarType */
    s32 count;          /* +0x34 array length (1 for scalars) */
    s32 byteSize;       /* +0x38 count * g_symTypeSize[type] */
    u8 data[4];         /* +0x3c values, followed by guard 0x61626364 */
} ClamiVariable;

enum ClamiVarGuard { CLAMI_VAR_GUARD = 0x61626364 };

/* One symbol table (24 bytes); index 0 = global table (parent of all). */
typedef struct ClamiSymTable {
    s32 inUse;          /* +0x00 */
    s32 parent;         /* +0x04 table searched next by recursive finds */
    LecList vars;       /* +0x08 ClamiVariable list */
} ClamiSymTable;

/* "SYMTABLE=insane_clami" interface (0x633610). Variable pointers are &ClamiVariable.data. */
typedef struct ClamiSymtabVtbl {
    void (*Reset)(void);                                                        /* +0x00 */
    s32 (*CreateTable)(s32 parent);                                             /* +0x04 */
    void (*DestroyTable)(s32 table);                                            /* +0x08 */
    s32 (*Save)(void *f);                                                       /* +0x0c */
    s32 (*Load)(void *f);                                                       /* +0x10 */
    void *(*Alloc)(s32 table, const char *name, s32 type, s32 count);           /* +0x14 */
    void *(*AllocN)(s32 table, const char *name, s32 type, s32 count, s32 nameLen); /* +0x18 */
    void (*Free)(void *var);                                                    /* +0x1c */
    void *(*Find)(s32 table, const char *name, s32 *type, s32 *count);          /* +0x20 */
    void *(*FindN)(s32 table, const char *name, s32 *type, s32 *count, s32 nameLen); /* +0x24 */
    s32 (*GetValue)(void *var, s32 index);                                      /* +0x28 */
    s32 (*SetValue)(void *var, s32 index, s32 value);                           /* +0x2c */
    s32 (*Rename)(s32 table, const char *name, void *var);                      /* +0x30 */
    s32 (*Resize)(s32 table, s32 count, void **var);                            /* +0x34 */
    void (*Dump)(const char *title, s32 table);                                 /* +0x38 */
} ClamiSymtabVtbl;

#include "Libs/insane/source/clami/value.h"   /* addresses in script values */

/* ---------------- Native bindings (registered with Script_Config tags 3/4) ---------------- */

enum ClamiFunctionFlags {
    CLAMI_FN_PASSCTX = 1,   /* native receives ClamiNativeCtx * as first argument */
    CLAMI_FN_RETSHORT = 4,  /* result sign-extended from 16 bits */
    CLAMI_FN_RETCHAR = 8,   /* result sign-extended from 8 bits */
    CLAMI_FN_VARIADIC = 0x100   /* ours: the native is a C function with "...", after one parameter (argc -1) or two */
};
typedef enum ClamiFunctionFlags ClamiFunctionFlags;

/* Native function table entry (24 bytes); table ends with name == 0.
 * The addresses among the arguments and results of a call are script values (value.h). Clami_CallFunction converts those that
 * the last two fields name, so that a native has ordinary pointer parameters. */
typedef struct ClamiFunction {
    const char *name;   /* +0x00 */
    void *fn;           /* +0x04 cdecl, up to 16 s32 args (+ctx) returning s32 */
    s32 argc;           /* +0x08 >= 0 exact count; < 0 at least -argc (max 16) */
    u32 flags;          /* +0x0c CLAMI_FN_* */
    u32 pointerArgs;    /* +0x10 0 in the original: bit n = argument n (without ctx) is an address, bit 16 = the result is */
    s32 formatArg;      /* +0x14 0 in the original: n = argument n - 1 is a printf format; the arguments of its %s are addresses */
} ClamiFunction;

/* Named integer constant (8 bytes); table ends with name == 0. */
typedef struct ClamiConstant {
    const char *name;
    s32 value;
} ClamiConstant;

/* ---------------- Code blocks and threads (Code.c, SCRIPT=insane_clami) ---------------- */

/* Code block: header + script text (allocated textSize + 0x10c; the same in every build). Code ids are 1-based. */
typedef struct ClamiCode {
    s32 symtab;          /* +0x000 statics table (created with parent = parentSymtab) */
    s32 parentSymtab;    /* +0x004 */
    s32 compiledStart;   /* +0x008 offset of the compiled stream in text (0 = source only) */
    s32 compiledEnd;     /* +0x00c */
    u32 flags;           /* +0x010 bit0: free automatically when no thread uses it */
    s32 textSize;        /* +0x014 */
    s16 threadRefs;      /* +0x018 recounted by Script_RunThreads */
    char name[40];       /* +0x01a */
    char xcodeFile[200]; /* +0x042 nonzero: text is loaded from this file (XCODE) */
    char text[2];        /* +0x10a source text, then compiled stream */
} ClamiCode;

/* Control nesting stack entry (24 bytes). */
typedef struct ClamiNest {
    s32 state;           /* +0x00 parser state (CLAMI_ST_*) */
    s16 kind;            /* +0x04 sub-kind (call type, decl type) */
    s16 pad06;
    s32 pos1;            /* +0x08 saved pc offset (loop start) or name offset */
    s32 pos2;            /* +0x0c saved pc offset (for-increment) or name length */
    s16 jumpPatch;       /* +0x10 compile: position of the "$j" placeholder */
    s16 mode;            /* +0x12 declarations: storage 0 local, 1 static, 2 public;
                            expressions: flags 8/0x10 (address-of / dereference) */
    s32 skip;            /* +0x14 nonzero: parse only, do not execute. bit0 inherited from the
                            enclosing entry, bit1 set here (false condition, compile pass) */
} ClamiNest;

/* Expression operand (20 bytes). */
typedef struct ClamiOperand {
    s32 nameOff;         /* +0x00 variable name offset from exec.base, -1 = rvalue */
    s32 nameLen;         /* +0x04 */
    s32 index;           /* +0x08 array index, -1 = none */
    s32 value;           /* +0x0c */
    s16 level;           /* +0x10 paren level */
    s16 pad12;
} ClamiOperand;

/* Expression evaluation frame, one per nesting level (0x198 bytes). */
typedef struct ClamiExprFrame {
    ClamiOperand operands[15]; /* +0x000 */
    s16 ops[15];         /* +0x12c operator stack (ops[opCount-1] on top) */
    s16 operandCount;    /* +0x14a */
    s16 opCount;         /* +0x14c */
    s16 level;           /* +0x14e current paren level */
    s32 unk150;          /* +0x150 */
    s32 args[16];        /* +0x154 call arguments */
    s16 argc;            /* +0x194 */
    s16 argBound;        /* +0x196 parameters bound so far (function prologue) */
} ClamiExprFrame;

/* Thread environment (ClamiExec + 0x5480); natives flagged CLAMI_FN_PASSCTX get a pointer to it. */
typedef struct ClamiNativeCtx {
    void *user;          /* +0x00 argument given to Script_RunThreads */
    s32 unk04;           /* +0x04 */
    s32 yield;           /* +0x08 nonzero: thread stops for this Script_RunThreads (sleep()) */
    s16 group;           /* +0x0c thread group run by Script_RunThreads */
    s16 pad0e;
    s32 locals;          /* +0x10 locals symtab (created per thread) */
    s32 statics;         /* +0x14 code block symtab */
    s32 globals;         /* +0x18 parent of statics (table given to Script_CreateCode) */
    s32 delayStart;      /* +0x1c time of the first call of a running Delay(), 0 = none */
    s32 repeat;          /* +0x20 set by a native: call it again next step (polling natives) */
    s32 unk24[2];        /* +0x24 */
    s32 self;            /* +0x2c own thread id (1-based) */
    s32 isRoot;          /* +0x30 no parent thread */
    s32 owner;           /* +0x34 owner tag given at start (Script_StopThreads) */
} ClamiNativeCtx;

/* Interpreter state of one thread (ClamiThread + 0xc). */
typedef struct ClamiExec {
    char *pc;            /* +0x0000 */
    char *base;          /* +0x0004 code text start (offsets are relative to it) */
    char *end;           /* +0x0008 */
    s16 token;           /* +0x000c last token read by a read state (9..15), or error */
    s16 pad0e;
    s32 tokValue;        /* +0x0010 last operand: constant value, or identifier/string offset from base */
    s32 tokLen;          /* +0x0014 identifier/string length */
    s32 result;          /* +0x0018 value of the last call / return */
    ClamiNest nest[50];  /* +0x001c */
    ClamiExprFrame frame[50]; /* +0x04cc */
    s16 depth;           /* +0x547c top of nest[]/frame[] */
    s16 pad547e;
    ClamiNativeCtx native; /* +0x5480 */
} ClamiExec;

/* Thread slot (0x54c4 bytes). Thread ids are 1-based; codeIndex 0 = free slot. */
typedef struct ClamiThread {
    s32 child;           /* +0x00 thread running a called script function */
    s32 parent;          /* +0x04 caller thread */
    s32 codeIndex;       /* +0x08 */
    ClamiExec exec;      /* +0x0c */
} ClamiThread;

/* "SCRIPT=insane_clami" interface (0x632cf0). */
typedef struct ClamiScriptVtbl {
    void (*Reset)(void);                                                    /* +0x00 */
    s32 (*CreateCode)(const char *text, s32 symtab, const char *name, s32 size, u32 flags); /* +0x04 */
    void (*FreeCode)(s32 code);                                             /* +0x08 */
    s32 (*Save)(void *f);                                                   /* +0x0c */
    s32 (*Load)(void *f);                                                   /* +0x10 */
    s32 (*ReadCode)(void *f, s32 symtab);                                   /* +0x14 */
    void (*WriteCode)(void *f, s32 code, s32 indent);                       /* +0x18 */
    char *(*GetSource)(s32 code);                                           /* +0x1c */
    s32 (*IsCodeRunning)(s32 code);                                         /* +0x20 */
    void (*StartThread)(s32 code, s32 owner);                               /* +0x24 */
    void (*StopThreads)(s32 owner);                                         /* +0x28 */
    s32 (*IsOwnerRunning)(s32 owner);                                       /* +0x2c */
    void (*RunThreads)(void *user, s32 group);                              /* +0x30 */
    s32 (*GetFunctionCount)(void);                                          /* +0x34 */
    ClamiFunction *(*GetFunction)(s32 i);                                   /* +0x38 */
    s32 (*GetConstantCount)(void);                                          /* +0x3c */
    ClamiConstant *(*GetConstant)(s32 i);                                   /* +0x40 */
} ClamiScriptVtbl;

/* Keyword table entry (statement tokens 0..27). */
typedef struct ClamiKeyword {
    const char *text;
    s32 len;
} ClamiKeyword;

/* Interpreter result codes (Clami_Execute, step functions); messages from Clami_ReportError. */
typedef enum ClamiError {
    CLAMI_DONE = -1,                    /* thread finished (end of code or return) */
    CLAMI_ERR_OUT_OF_MEMORY = -0xc8,    /* "Out of Memory. Space Alloc Failed." */
    CLAMI_ERR_SYNTAX = -0xc9,           /* "Syntax error." */
    CLAMI_ERR_EOF = -0xca,              /* "Unexpected end of file." */
    CLAMI_ERR_NESTING = -0xcb,          /* "Nesting stack overflow." */
    CLAMI_ERR_BAD_OPERAND = -0xcd,      /* "Illegal operand found evaluating expression." */
    CLAMI_ERR_OPERAND_OVERFLOW = -0xce, /* "Operand stack overflow evaluating expression." */
    CLAMI_ERR_BAD_OPERATOR = -0xcf,     /* "Illegal operator found evaluating expression." */
    CLAMI_ERR_OPERATOR_OVERFLOW = -0xd0,/* "Operator stack overflow evaluating expression." */
    CLAMI_ERR_UNEXPECTED_RPAREN = -0xd1,/* "Unexpected ')' found. Mismatched parentheses." */
    CLAMI_ERR_UNEXPECTED_RBRACE = -0xd2,/* "Unexpected '}' found. Mismatched braces." */
    CLAMI_ERR_UNEXPECTED_ELSE = -0xd3,  /* "Unexpected 'else' found." */
    CLAMI_ERR_MISSING_QUOTE = -0xd7,    /* "Missing '\"' quote." */
    CLAMI_ERR_NOT_STATIC = -0xd8,       /* "Expression is not static." */
    CLAMI_ERR_FUNC_UNKNOWN = -0xd9,     /* "Function Unknown." */
    CLAMI_ERR_VAR_UNKNOWN = -0xda,      /* "Variable Unknown." */
    CLAMI_ERR_MISSING_WHILE = -0xdc,    /* "Missing 'while' keyword." */
    CLAMI_ERR_LPAREN_EXPECTED = -0xdd,  /* "Syntax Error. '(' expected." */
    CLAMI_ERR_RPAREN_EXPECTED = -0xde,  /* "Syntax Error. ')' expected." */
    CLAMI_ERR_RBRACE_EXPECTED = -0xdf,  /* "Syntax Error. '}' expected." */
    CLAMI_ERR_RBRACKET_EXPECTED = -0xe0,/* "Syntax Error. ']' expected." */
    CLAMI_ERR_TYPE_EXPECTED = -0xe2,    /* "Syntax Error. Variable type expected." */
    CLAMI_ERR_SYMBOL_EXPECTED = -0xe3,  /* "Syntax Error. Symbol Name expected." */
    CLAMI_ERR_SEMICOLON_EXPECTED = -0xe4, /* "Syntax Error. ';' expected." */
    CLAMI_ERR_WRONG_ARGS = -0xe5,       /* "Received wrong number of parameters." */
    CLAMI_ERR_ASSIGN_TO_EXPR = -0xe6,   /* "Cannot assign a value to an expression." */
    CLAMI_ERR_DIV_ZERO = -0xe8,         /* "Attempted divide-by-zero." */
    CLAMI_ERR_ADDRESS_OF = -0xe9,       /* "Can only return address of variable." */
    CLAMI_ERR_INDEX = -0xeb,            /* "Array Index out of bounds." */
    CLAMI_ERR_CONDITIONAL = -0xec,      /* "Malformed conditional expression." */
    CLAMI_ERR_POINTER_EXPECTED = -0xed, /* "Pointer variable expected." */
    CLAMI_ERR_COMPILE_SPACE = -0xee     /* "Not enough Space to compile script." */
} ClamiError;

/* Parser states (ClamiNest.state). 0x80 is or-ed into control states whose condition was false. */
typedef enum ClamiState {
    CLAMI_ST_TOP = 0,          /* run statements until end of code */
    CLAMI_ST_PROLOGUE = 1,     /* called function: "(" parameter list */
    CLAMI_ST_PROLOGUE2 = 2,
    CLAMI_ST_PARAM_TYPE = 3,
    CLAMI_ST_PARAM_NAME = 4,
    CLAMI_ST_STATEMENT = 5,    /* read a statement keyword and dispatch */
    CLAMI_ST_CONSUME = 6,      /* read one keyword (else, while, type after static) */
    CLAMI_ST_PEEK = 7,         /* peek the next keyword (looking for else) */
    CLAMI_ST_EXPR = 8,         /* evaluate an expression (0x46..0x4e while running) */
    CLAMI_ST_READ_OPERAND = 9, /* token readers: result in exec.token (+ tokValue/tokLen) */
    CLAMI_ST_READ_OPERATOR = 10,
    CLAMI_ST_READ_UNARY_OP = 11,
    CLAMI_ST_READ_IDENT = 12,
    CLAMI_ST_READ_DECLEND = 13,
    CLAMI_ST_READ_TERM = 14,
    CLAMI_ST_SKIP_BODY = 15,
    CLAMI_ST_IF = 0x11, CLAMI_ST_IF_THEN = 0x12, CLAMI_ST_IF_PEEK = 0x13, CLAMI_ST_IF_ELSE = 0x14,
    CLAMI_ST_IF_END = 0x15,
    CLAMI_ST_WHILE = 0x16, CLAMI_ST_WHILE_BODY = 0x17,
    CLAMI_ST_FOR_INIT = 0x19, CLAMI_ST_FOR_COND = 0x1a, CLAMI_ST_FOR_INCR = 0x1b,
    CLAMI_ST_FOR_BODY = 0x1c, CLAMI_ST_FOR_NEXT = 0x1d,
    CLAMI_ST_DO = 0x23, CLAMI_ST_DO_WHILE = 0x24, CLAMI_ST_DO_COND = 0x25, CLAMI_ST_DO_END = 0x26,
    CLAMI_ST_RETURN = 0x27, CLAMI_ST_BLOCK = 0x28,
    CLAMI_ST_DECL = 0x32, CLAMI_ST_DECL_NAME = 0x33, CLAMI_ST_DECL_PROC = 0x34,
    CLAMI_ST_DECL_ARRAY = 0x3d, CLAMI_ST_DECL_ARRAY_END = 0x3e, CLAMI_ST_DECL_INIT = 0x3f,
    CLAMI_ST_DECL_LIST = 0x40, CLAMI_ST_DECL_STRING = 0x41,
    CLAMI_ST_EXPR_START = 0x46, CLAMI_ST_EXPR_OPERAND = 0x47, CLAMI_ST_EXPR_INDEX = 0x48,
    CLAMI_ST_EXPR_CALL = 0x49, CLAMI_ST_EXPR_ARG = 0x4a, CLAMI_ST_EXPR_CALLED = 0x4b,
    CLAMI_ST_EXPR_TERM = 0x4c, CLAMI_ST_EXPR_OPERATOR = 0x4d, CLAMI_ST_EXPR_INVOKE = 0x4e,
    CLAMI_ST_SKIPPED = 0x80
} ClamiState;
