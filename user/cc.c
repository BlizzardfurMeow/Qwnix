/* cc - a tiny C compiler for Qwnix.
 *
 * Compiles a practical subset of C to a static ELF32 i386 executable
 * that the kernel's loader runs directly (base 0x100000, entered with
 * ESP pointing at argc, exactly like user/start.asm programs).
 *
 * Usage:  cc [-o OUTFILE] SOURCE.c
 *
 * Supported subset:
 *   - types: int, char, unsigned, void; pointers (any depth of *),
 *     arrays with constant sizes. unsigned affects < > <= >= (unsigned
 *     setcc), >> (shr instead of sar) and zero-extension of char loads;
 *     / % and /= %= stay signed, function returns are treated as signed
 *   - declarations with initializers: constants, char literals, string
 *     literals (char arrays and char* / char[] = "text")
 *   - statements: blocks, if/else, while, do-while, for (C99-style
 *     init declaration allowed), return, break, continue, declarations
 *   - expressions: assignment (= += -= *= /= %=), ternary ?:, ||, &&,
 *     |, ^, &, == != < > <= >=, << >>, + - * / %, unary ! ~ - +,
 *     prefix/postfix ++ --, casts, function calls, array indexing,
 *     pointer dereference and address-of
 *   - functions with int/char/void return, recursion, forward
 *     references within one file
 *   - built-in syscalls: sys_exit, sys_read, sys_write, sys_open,
 *     sys_close, sys_mkdir, sys_unlink, sys_rename, sys_opendir,
 *     sys_readdir, sys_stat, sys_date, sys_rmdir, sys_fsstat,
 *     sys_chmod, sys_chown - calling them compiles straight to
 *     "mov eax, N; ...; int 0x81" (args in EBX/ECX/EDX, <= 3 args)
 *
 *   - structs: "struct NAME { type field; ... };" definitions and
 *     "struct NAME var;" locals with '.' member access (value semantics;
 *     no struct pointers, no '->')
 *   - libc: the functions in libc_blob.h (malloc, sprintf, strlen, ...)
 *     compile to a cdecl call into the embedded libc blob; calls with
 *     2+ args emit a runtime stack-pair swap
 *
 * Not supported: unions, enums, typedefs, floats, long/short,
 * variadic functions, multiple translation units, #include (lines
 * starting with '#' are skipped), sizeof, pointer arithmetic scaling
 * for + / - (use indexing, which does scale), unsigned / % (signed
 * only), unsigned function returns, pointees treated as signed,
 * struct pointers and '->'.
 *
 * Implementation: one-pass precedence-climbing parser emitting x86
 * directly ("result in EAX"), no AST. Locals live in an ebp-relative
 * frame; globals are file-backed data. Cross-references (calls, global
 * addresses, string addresses) go through a fixup table resolved once
 * the section sizes are known. Output is a single PT_LOAD ELF32
 * (RWX) at 0x100000.
 */

#include "qwnix.h"
#include "ulib.h"
#include "libc_blob.h"

#define CC_BASE      0x00100000      /* load address, matches linker.ld */
#define CC_MAX_SRC   (64 * 1024)     /* source size limit               */
#define CC_MAX_CODE  (128 * 1024)    /* emitted code limit              */
#define CC_MAX_ROD   (16 * 1024)     /* string literal limit            */
#define CC_MAX_DAT   (16 * 1024)     /* initialized data limit          */
#define CC_MAX_FN    64
#define TEXT_OFF     128             /* code starts at file offset 128 (2 phdrs + padding) */
#define CC_MAX_GV    128
#define CC_MAX_LV    256
#define CC_MAX_FIX   512
#define CC_MAX_NEST  16
#define CC_MAX_PATCH 64
#define CC_NAME_MAX  24

/* ------------------------------------------------------------------ */
/* error reporting                                                      */
/* ------------------------------------------------------------------ */

static int cc_err;                   /* set on the first error */
static int cc_line;                  /* current source line */

static void out(const char *s)
{
    sys_write(1, (char *)s, ulen(s));
}

static void outn(const char *s, int n)
{
    sys_write(1, (char *)s, n);
}

static void outi(int v)
{
    char b[16];
    out(uitoa(v, b));
}

static void cerror(const char *msg)
{
    if (cc_err)
        return;                      /* keep the first error only */
    cc_err = 1;
    out("cc: line ");
    outi(cc_line);
    out(": error: ");
    out(msg);
    out("\n");
}

/* ------------------------------------------------------------------ */
/* tokens and lexer                                                     */
/* ------------------------------------------------------------------ */

enum {
    T_EOF = 0, T_ID, T_NUM, T_STR, T_PUNCT, T_KW
};

enum {
    /* punctuation and keyword values. next_tok() returns these directly,
     * so they must not collide with the T_* token types (0..5) above. */
    P_EOF = 16,
    P_IDENT_UNUSED,                  /* keeps the enum compact */
    P_LPAREN, P_RPAREN, P_LBRACE, P_RBRACE, P_LBRACK, P_RBRACK,
    P_SEMI, P_COMMA, P_PLUS, P_MINUS, P_STAR, P_SLASH, P_PCT,
    P_AMP, P_PIPE, P_CARET, P_BANG, P_TILDE, P_QUEST, P_COLON,
    P_ASSIGN, P_EQ, P_NE, P_LT, P_GT, P_LE, P_GE,
    P_ANDAND, P_OROR, P_PLUSPLUS, P_MINUSMINUS,
    P_PLUSEQ, P_MINEQ, P_STAREQ, P_SLASHEQ, P_PCTEQ,
    P_SHL, P_SHR, P_ARROW, P_DOT,
    /* keywords (T_KW values) */
    K_INT, K_CHAR, K_VOID, K_UNSIGNED,
    K_IF, K_ELSE, K_WHILE, K_FOR, K_DO, K_RETURN, K_BREAK, K_CONTINUE,
    K_STRUCT, K_ENUM, K_TYPEDEF, K_FLOAT, K_DOUBLE, K_LONG, K_SHORT
};

static char src[CC_MAX_SRC + 1];
static int sp;                       /* read position in src */
static int tok_start;                /* src offset of the token just lexed */

static int tok_type, tok_val, tok_slen;
static char tok_name[CC_NAME_MAX];
static char tok_str[CC_MAX_ROD];     /* unescaped string-literal bytes */

/* One-token lookahead by rewinding sp to the token's start (unget_tok):
 * the next lex re-reads the token and refreshes tok_name/tok_val/tok_str,
 * so token data is never stale across an unget. (A queue storing only the
 * token number loses the name/value when a speculative parse ungets a
 * different token into the same slot - that corrupted the assign-LHS
 * rollback and made "return n;" fail with "expected an expression".) */
static void lexer_save(int *svp, int *linep)
{
    *svp = sp; *linep = cc_line;
}

static void lexer_restore(int svp, int line)
{
    sp = svp; cc_line = line;
}

static int lex_one(void);            /* defined below */

static int next_tok(void)
{
    return lex_one();
}

static int is_id_start(int c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static int is_id_char(int c)
{
    return is_id_start(c) || (c >= '0' && c <= '9');
}

static int is_digit(int c)
{
    return c >= '0' && c <= '9';
}

static int hexval(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* Two-char punctuators first; table of {text, punct value}. */
static const struct { const char *t; int v; } p2[] = {
    { "++", P_PLUSPLUS }, { "--", P_MINUSMINUS },
    { "+=", P_PLUSEQ },   { "-=", P_MINEQ },
    { "*=", P_STAREQ },   { "/=", P_SLASHEQ },
    { "%=", P_PCTEQ },    { "<<", P_SHL },
    { ">>", P_SHR },      { "<=", P_LE },
    { ">=", P_GE },       { "==", P_EQ },
    { "!=", P_NE },       { "&&", P_ANDAND },
    { "||", P_OROR },     { "->", P_ARROW },
};

static const struct { const char *t; int v; } p1[] = {
    { "(", P_LPAREN },  { ")", P_RPAREN },
    { "{", P_LBRACE },  { "}", P_RBRACE },
    { "[", P_LBRACK },  { "]", P_RBRACK },
    { ";", P_SEMI },    { ",", P_COMMA },
    { "+", P_PLUS },    { "-", P_MINUS },
    { "*", P_STAR },    { "/", P_SLASH },
    { "%", P_PCT },     { "&", P_AMP },
    { "|", P_PIPE },    { "^", P_CARET },
    { "!", P_BANG },    { "~", P_TILDE },
    { "?", P_QUEST },   { ":", P_COLON },
    { "=", P_ASSIGN },  { "<", P_LT },
    { ">", P_GT },      { ".", P_DOT },
};

static const struct { const char *t; int v; } kw[] = {
    { "int", K_INT },       { "char", K_CHAR },
    { "void", K_VOID },     { "unsigned", K_UNSIGNED },
    { "if", K_IF },         { "else", K_ELSE },
    { "while", K_WHILE },   { "for", K_FOR },
    { "do", K_DO },         { "return", K_RETURN },
    { "break", K_BREAK },   { "continue", K_CONTINUE },
    { "struct", K_STRUCT }, { "enum", K_ENUM },
    { "typedef", K_TYPEDEF },{ "float", K_FLOAT },
    { "double", K_DOUBLE }, { "long", K_LONG },
    { "short", K_SHORT },
};

static int cur(void)
{
    return (unsigned char)src[sp];
}

static int esc_char(int c)
{
    switch (c) {
    case 'n': return '\n';
    case 't': return '\t';
    case 'r': return '\r';
    case '0': return '\0';
    case '\\': return '\\';
    case '"': return '"';
    case '\'': return '\'';
    }
    return -1;
}

static int lex_one(void)
{
    for (;;) {
        int c = cur();
        if (c == '\n') { cc_line++; sp++; continue; }
        if (c == ' ' || c == '\t' || c == '\r' || c == '\v' || c == '\f') {
            sp++; continue;
        }
        if (c == '/' && src[sp + 1] == '/') {
            while (src[sp] && src[sp] != '\n') sp++;
            continue;
        }
        if (c == '/' && src[sp + 1] == '*') {
            sp += 2;
            while (src[sp] && !(src[sp] == '*' && src[sp + 1] == '/')) {
                if (src[sp] == '\n') cc_line++;
                sp++;
            }
            if (!src[sp]) { cerror("unterminated comment"); return T_EOF; }
            sp += 2;
            continue;
        }
        if (c == '#') {              /* preprocessor line: skip it */
            while (src[sp] && src[sp] != '\n') sp++;
            continue;
        }
        break;
    }

    tok_start = sp;                  /* rewind point for unget_tok */
    int c = cur();
    /* EOF token: return P_EOF (the value parsers test for), not the T_EOF
     * token-type (0) - a mismatch made every top level look like a stray
     * '}' and every block look like it ended mid-statement. */
    if (!c) { tok_type = T_EOF; return P_EOF; }

    if (is_id_start(c)) {
        int n = 0;
        while (is_id_char(cur()) && n < CC_NAME_MAX - 1)
            tok_name[n++] = (char)cur(), sp++;
        tok_name[n] = 0;
        for (unsigned i = 0; i < sizeof(kw) / sizeof(kw[0]); i++)
            if (ucmp(tok_name, kw[i].t) == 0) {
                tok_type = T_KW;
                return kw[i].v;
            }
        tok_type = T_ID;
        return T_ID;
    }

    if (is_digit(c)) {
        int v = 0;
        if (c == '0' && (src[sp + 1] == 'x' || src[sp + 1] == 'X')) {
            sp += 2;
            if (hexval(cur()) < 0) { cerror("bad hex constant"); return T_EOF; }
            while (hexval(cur()) >= 0) { v = v * 16 + hexval(cur()); sp++; }
        } else {
            while (is_digit(cur())) { v = v * 10 + (cur() - '0'); sp++; }
        }
        if (cur() == 'u' || cur() == 'U') sp++;   /* ignore suffix */
        tok_type = T_NUM;
        tok_val = v;
        return T_NUM;
    }

    if (c == '\'') {                 /* char literal */
        sp++;
        int v;
        if (cur() == '\\') {
            sp++;
            int e = esc_char(cur());
            if (e < 0 && cur() >= '0' && cur() <= '7') {
                v = 0;
                while (cur() >= '0' && cur() <= '7') { v = v * 8 + (cur() - '0'); sp++; }
            } else if (e < 0) {
                cerror("bad escape in char literal");
                return T_EOF;
            } else {
                v = e;
                sp++;
            }
        } else if (!cur()) {
            cerror("unterminated char literal");
            return T_EOF;
        } else {
            v = (unsigned char)cur();
            sp++;
        }
        if (cur() != '\'') { cerror("unterminated char literal"); return T_EOF; }
        sp++;
        tok_type = T_NUM;
        tok_val = v;
        return T_NUM;
    }

    if (c == '"') {                  /* string literal */
        sp++;
        int n = 0;
        for (;;) {
            int d = cur();
            if (!d) { cerror("unterminated string literal"); return T_EOF; }
            if (d == '"') { sp++; break; }
            int e;
            if (d == '\\') {
                sp++;
                d = cur();
                if (d == '\\') e = '\\';
                else if (d == '"') e = '"';
                else if (d == '\'') e = '\'';
                else if (d == 'n') e = '\n';
                else if (d == 't') e = '\t';
                else if (d == 'r') e = '\r';
                else if (d == '0') e = '\0';
                else { cerror("bad escape in string literal"); return T_EOF; }
                sp++;
            } else {
                e = d;
                sp++;
            }
            if (n < CC_MAX_ROD - 1)
                tok_str[n++] = (char)e;
        }
        tok_str[n] = 0;
        tok_type = T_STR;
        tok_slen = n;
        return T_STR;
    }

    for (unsigned i = 0; i < sizeof(p2) / sizeof(p2[0]); i++)
        if (src[sp] == p2[i].t[0] && src[sp + 1] == p2[i].t[1]) {
            sp += 2;
            tok_type = T_PUNCT;
            return p2[i].v;
        }
    for (unsigned i = 0; i < sizeof(p1) / sizeof(p1[0]); i++)
        if (src[sp] == p1[i].t[0]) {
            sp++;
            tok_type = T_PUNCT;
            return p1[i].v;
        }

    {
        char b[64];
        int n = 0;
        const char *pre = "cc: line ";
        while (*pre) b[n++] = *pre++;
        char nb[16];
        const char *q = uitoa(cc_line, nb);
        while (*q) b[n++] = *q++;
        const char *mid = ": error: unexpected character '";
        while (*mid) b[n++] = *mid++;
        b[n++] = (char)c;
        b[n++] = '\'';
        b[n++] = '\n';
        outn(b, n);
        cc_err = 1;
        return T_EOF;
    }
}/* ------------------------------------------------------------------ */
/* symbol tables                                                        */
/* ------------------------------------------------------------------ */

struct gvar {
    char name[CC_NAME_MAX];
    int es, pes;            /* value size (1=char, 4=other), pointee size */
    int us, arr_us;         /* unsigned flag: the scalar / array elements */
    int off;                /* offset in dat[] */
    int isarr;
    int arr_es;             /* element size when isarr (1 or 4) */
};
static struct gvar gv[CC_MAX_GV];
static int ngv;

struct func {
    char name[CC_NAME_MAX];
    int code_off;           /* offset in code[], -1 = used but not defined */
    int ret_es;             /* 0=void, 1=char, 4=int */
    int npar;
    int par_es[8], par_pes[8];
};
static struct func fn[CC_MAX_FN];
static int nfn;

struct lvar {
    char name[CC_NAME_MAX];
    int es, pes;
    int us, arr_us;         /* unsigned flag: the scalar / array elements */
    int off;                /* negative offset from ebp */
    int isarr;
    int arr_es;
    int bytes;              /* slot size when isarr */
    int cur_sdef;           /* struct definition index (-1 = not a struct) */
};
static struct lvar lv[CC_MAX_LV];
static int nlv;
static int frame_used;      /* bytes allocated below ebp in this function */

struct fixup {
    int sec;                /* 0=code, 1=dat */
    int pos;                /* offset of the 4-byte field */
    int kind;               /* 0=call(name) 1=global addr(name) 2=string addr(idx) 3=libc call(name) */
    int idx;
    char nm[CC_NAME_MAX];
};
static struct fixup fx[CC_MAX_FIX];
static int nfx;

struct loopctx {
    int brk[CC_MAX_PATCH], nbrk;
    int cont[CC_MAX_PATCH], ncont;
};
static struct loopctx lp[CC_MAX_NEST];
static int nlp;

/* struct definitions */
#define CC_MAX_STRUCT 32
#define CC_MAX_FIELDS 32
struct sfield {
    char name[CC_NAME_MAX];
    int es, pes;          /* field type: 1=char, 4=int, or pointer */
    int us;               /* unsigned flag */
    int off;              /* offset within the struct */
};
struct sdef {
    char name[CC_NAME_MAX];
    int size;             /* total struct size in bytes */
    int nfields;
    struct sfield fields[CC_MAX_FIELDS];
};
static struct sdef sdefs[CC_MAX_STRUCT];
static int nsdef;

static int cur_es, cur_pes;   /* type of the expression just parsed */
static int cur_us;            /* 1 = the expression just parsed is unsigned */
static int addr_mode;         /* 1: primaries leave addresses, not values */
static int cur_sdef = -1;     /* struct type of the last identifier (-1 = not a struct) */

static struct lvar *find_lv(const char *n)
{
    for (int i = nlv - 1; i >= 0; i--)
        if (ucmp(lv[i].name, n) == 0)
            return &lv[i];
    return 0;
}

static struct gvar *find_gv(const char *n)
{
    for (int i = 0; i < ngv; i++)
        if (ucmp(gv[i].name, n) == 0)
            return &gv[i];
    return 0;
}

static struct func *find_fn(const char *n)
{
    for (int i = 0; i < nfn; i++)
        if (ucmp(fn[i].name, n) == 0)
            return &fn[i];
    return 0;
}

static struct sdef *find_sdef(const char *n)
{
    for (int i = 0; i < nsdef; i++)
        if (ucmp(sdefs[i].name, n) == 0)
            return &sdefs[i];
    return 0;
}

static struct func *fn_get(const char *n)
{
    struct func *f = find_fn(n);
    if (f)
        return f;
    if (nfn >= CC_MAX_FN) {
        cerror("too many functions");
        return 0;
    }
    f = &fn[nfn++];
    ucopy(f->name, n, CC_NAME_MAX - 1);
    f->name[CC_NAME_MAX - 1] = 0;
    f->code_off = -1;
    f->ret_es = 4;
    f->npar = 0;
    return f;
}

static void fix_add(int sec, int pos, int kind, int idx, const char *nm)
{
    if (nfx >= CC_MAX_FIX) {
        cerror("too many cross-references");
        return;
    }
    fx[nfx].sec = sec;
    fx[nfx].pos = pos;
    fx[nfx].kind = kind;
    fx[nfx].idx = idx;
    int i = 0;
    /* kind==2 (string-address) fixups carry no name (nm == 0); the name is
     * only read back for kind 0/1, so skip the copy when nm is null. */
    while (nm && nm[i] && i < CC_NAME_MAX - 1) {
        fx[nfx].nm[i] = nm[i];
        i++;
    }
    fx[nfx].nm[i] = 0;
    nfx++;
}

/* ------------------------------------------------------------------ */
/* output buffers and emitter primitives                                */
/* ------------------------------------------------------------------ */

static char code[CC_MAX_CODE];
static int clen;
static int entry_off;                          /* code offset of the entry stub */
static char rod[CC_MAX_ROD];
static int rlen;
static char dat[CC_MAX_DAT];
static int dlen;

static void eb(int b)
{
    if (clen >= CC_MAX_CODE) {
        cerror("code too large");
        return;
    }
    code[clen++] = (char)(unsigned char)b;
}

static void ed(int v)
{
    eb(v);
    eb(v >> 8);
    eb(v >> 16);
    eb(v >> 24);
}

static void patch32(int sec, int pos, int v)
{
    char *b = (sec == 0) ? code : dat;
    b[pos]     = (char)(unsigned char)v;
    b[pos + 1] = (char)(unsigned char)(v >> 8);
    b[pos + 2] = (char)(unsigned char)(v >> 16);
    b[pos + 3] = (char)(unsigned char)(v >> 24);
}

/* append a NUL-terminated string literal to rodata, deduplicated */
static int rod_add(const char *s, int len)
{
    for (int i = 0; i + len + 1 <= rlen; i++)
        if (ucmpn(rod + i, s, len) == 0 && rod[i + len] == 0)
            return i;
    if (rlen + len + 1 > CC_MAX_ROD) {
        cerror("string literals too large");
        return 0;
    }
    for (int i = 0; i < len; i++)
        rod[rlen++] = s[i];
    rod[rlen++] = 0;
    return rlen - len - 1;
}

/* --- x86 primitives (encodings per the Intel manuals; rel32 values
 * are buffer-relative because BASE cancels between target and next-ip) --- */

#define PUSH_EAX()    eb(0x50)
#define PUSH_ECX()    eb(0x51)
#define POP_EAX()     eb(0x58)
#define POP_ECX()     eb(0x59)
#define POP_EDX()     eb(0x5A)
#define POP_EBX()     eb(0x5B)
#define XCHG_EAX_CX() eb(0x91)

/* eax = [eax]; char loads sign-extend unless the type is unsigned */
static void emit_load_eax(int es, int us)
{
    if (es == 1) { eb(0x0F); eb(us ? 0xB6 : 0xBE); eb(0x00); } /* movzx/movsx */
    else         { eb(0x8B); eb(0x00); }                        /* mov eax,[eax] */
}

/* ecx = [eax] */
static void emit_load_ecx(int es, int us)
{
    if (es == 1) { eb(0x0F); eb(us ? 0xB6 : 0xBE); eb(0x08); } /* movzx/movsx */
    else         { eb(0x8B); eb(0x08); }                        /* mov ecx,[eax] */
}

/* [ecx] = eax (low byte for char) */
static void emit_store_ecx(int es)
{
    if (es == 1) { eb(0x88); eb(0x01); }
    else         { eb(0x89); eb(0x01); }
}

/* [edx] = eax */
static void emit_store_edx(int es)
{
    if (es == 1) { eb(0x88); eb(0x02); }
    else         { eb(0x89); eb(0x02); }
}

/* binary op with eax=left, ecx=right */
static void emit_binop(int op)
{
    switch (op) {
    case P_PLUS:  eb(0x01); eb(0xC8); break;            /* add eax,ecx   */
    case P_MINUS: eb(0x29); eb(0xC8); break;            /* sub eax,ecx   */
    case P_AMP:   eb(0x21); eb(0xC8); break;            /* and eax,ecx   */
    case P_PIPE:  eb(0x09); eb(0xC8); break;            /* or  eax,ecx   */
    case P_CARET: eb(0x31); eb(0xC8); break;            /* xor eax,ecx   */
    case P_STAR:  eb(0x0F); eb(0xAF); eb(0xC1); break;  /* imul eax,ecx  */
    case P_SLASH:                                       /* idiv: eax/ecx */
        eb(0x31); eb(0xD2);                             /* xor edx,edx   */
        eb(0xF7); eb(0xF9); break;                      /* idiv ecx      */
    case P_PCT:
        eb(0x31); eb(0xD2);
        eb(0xF7); eb(0xF9);
        eb(0x89); eb(0xD0); break;                      /* mov eax,edx   */
    default: break;
    }
}

/* cmp eax,ecx then set<cc> cl + movzx eax,cl -> eax in {0,1} */
static void emit_cmp_setcc(int setop)
{
    eb(0x39); eb(0xC8);                                 /* cmp eax,ecx   */
    eb(0x0F); eb(setop); eb(0xC1);                      /* set<cc> cl     */
    eb(0x0F); eb(0xB6); eb(0xC1);                       /* movzx eax,cl   */
}

/* test eax,eax; j<cc> -> returns rel32 field position */
static int emit_test_jcc(int jcc)
{
    eb(0x85); eb(0xC0);                                 /* test eax,eax  */
    eb(0x0F); eb(jcc);
    int p = clen;
    ed(0);
    return p;
}

static int emit_jmp(void)
{
    eb(0xE9);
    int p = clen;
    ed(0);
    return p;
}

static void patch_jump(int p, int target)
{
    patch32(0, p, target - p - 4);
}

static void emit_call(const char *nm)
{
    eb(0xE8);
    int p = clen;
    ed(0);
    fix_add(0, p, 0, 0, nm);
}

/* load the address of a variable into eax (local: lea; global: fixup) */
static void emit_local_addr(struct lvar *v)
{
    int off = v->off;
    if (off >= -128 && off <= 127) { eb(0x8D); eb(0x45); eb(off); }
    else                            { eb(0x8D); eb(0x85); ed(off); }
}

static void emit_global_addr(struct gvar *g)
{
    eb(0xB8);
    int p = clen;
    ed(0);                                             /* mov eax,imm32 */
    fix_add(0, p, 1, 0, g->name);
}

/* store eax into [ebp+off] */
static void emit_local_store(int off, int es)
{
    if (off >= -128 && off <= 127) {
        eb(es == 1 ? 0x88 : 0x89); eb(0x45); eb(off);
    } else {
        eb(es == 1 ? 0x88 : 0x89); eb(0x85); ed(off);
    }
}

/* eax = [ebp+off]; char loads sign-extend unless unsigned */
static void emit_local_load(int off, int es, int us)
{
    if (off >= -128 && off <= 127) {
        if (es == 1) { eb(0x0F); eb(us ? 0xB6 : 0xBE); eb(0x45); eb(off); }
        else         { eb(0x8B); eb(0x45); eb(off); }
    } else {
        if (es == 1) { eb(0x0F); eb(us ? 0xB6 : 0xBE); eb(0x85); ed(off); }
        else         { eb(0x8B); eb(0x85); ed(off); }
    }
}/* ------------------------------------------------------------------ */
/* expression parser: precedence climbing, emitting x86 as we go.      */
/* Every expression leaves its result in EAX; cur_es/cur_pes carry its */
/* type (es: 1=char, 4=int/pointer/other; pes: pointee size, 0=none).  */
/*                                                                     */
/* addr_mode makes primaries leave an ADDRESS instead of a value, so   */
/* assignment / ++ / -- / & can reach the lvalue's storage. The parser */
/* speculates the left-hand side in addr_mode and rolls back (lexer +  */
/* code + fixups) when what follows is not an assignment operator.     */
/* ------------------------------------------------------------------ */

static int addr_valid;      /* last addr_mode parse produced a real lvalue */
static int addr_is_arr;     /* ... and it was an array (for &) */
static int addr_ptr;        /* ... and eax holds a pointer's own slot: an
                             * index into it must first load the value */
static int addr_elem_us;    /* element signedness of the array being indexed */

static void parse_expr(void);
static void parse_cond(void);
static void parse_lor(void);
static void parse_land(void);
static void parse_bor(void);
static void parse_bxor(void);
static void parse_band(void);
static void parse_eq(void);
static void parse_rel(void);
static void parse_shift(void);
static void parse_add(void);
static void parse_mul(void);
static void parse_unary(void);
static void parse_postfix(void);
static void parse_primary(void);
static void parse_assign(void);

static void unget_tok(int t)
{
    (void)t;
    sp = tok_start;                  /* re-lex from the token's first char */
}

/* syscall builtins: name -> syscall number (args in EBX/ECX/EDX) */
static const struct { const char *n; int v; } sysmap[] = {
    { "sys_exit", 1 },   { "sys_read", 3 },    { "sys_write", 4 },
    { "sys_open", 5 },   { "sys_close", 6 },   { "sys_mkdir", 8 },
    { "sys_unlink", 10 },{ "sys_rename", 11 }, { "sys_opendir", 12 },
    { "sys_readdir", 13 },{ "sys_stat", 14 },  { "sys_date", 15 },
    { "sys_rmdir", 16 }, { "sys_fsstat", 17 }, { "sys_chmod", 18 },
    { "sys_chown", 19 }, { "sys_fork", 20 },  { "sys_wait", 21 },
    { "sys_exec", 22 },  { "sys_getenv", 23 },
};

static int syscall_number(const char *nm)
{
    for (unsigned i = 0; i < sizeof(sysmap) / sizeof(sysmap[0]); i++)
        if (ucmp(nm, sysmap[i].n) == 0)
            return sysmap[i].v;
    return -1;
}

static int libc_func_index(const char *nm)
{
    for (int i = 0; i < N_LIBC_FUNCS; i++)
        if (ucmp(nm, libc_funcs[i].name) == 0)
            return i;
    return -1;
}

/* --- type parsing (declarations and casts) --- */

static int parse_type_from(int first, int *base_es, int *stars, int *us)
{
    *us = 0;
    int t = first;
    if (t == K_UNSIGNED) {
        *us = 1;
        t = next_tok();
        if (t == K_INT)       *base_es = 4;
        else if (t == K_CHAR) *base_es = 1;
        else {
            /* bare "unsigned" means "unsigned int" */
            unget_tok(t);
            *base_es = 4;
        }
    } else if (t == K_INT)                 *base_es = 4;
    else if (t == K_CHAR)                  *base_es = 1;
    else if (t == K_VOID)                  *base_es = 0;
    else if (t == K_STRUCT) {
        /* structs are only declared as "struct NAME var;" statements;
         * they are not a type usable in casts, params, or globals yet */
        cerror("struct types may only be used as 'struct NAME var;' declarations");
        return 0;
    }
    else if (t == K_ENUM || t == K_TYPEDEF ||
             t == K_FLOAT || t == K_DOUBLE || t == K_LONG || t == K_SHORT) {
        cerror("this type is not supported by this tiny compiler");
        return 0;
    }
    else { cerror("expected a type (int, char, void)"); return 0; }

    *stars = 0;
    for (;;) {
        int u = next_tok();
        if (u == P_STAR) { (*stars)++; continue; }
        unget_tok(u);
        break;
    }
    return 1;
}

/* --- function call / syscall --- */

static void do_call(const char *nm)
{
    int nargs = 0;
    int t = next_tok();
    if (t == P_RPAREN) {
        /* no arguments */
    } else {
        unget_tok(t);
        for (;;) {
            parse_assign();
            if (cc_err)
                return;
            nargs++;
            PUSH_EAX();
            t = next_tok();
            if (t == P_COMMA)
                continue;
            if (t == P_RPAREN)
                break;
            cerror("expected ',' or ')' in argument list");
            return;
        }
    }

    int sysn = syscall_number(nm);
    if (sysn >= 0) {
        if (nargs > 3) {
            cerror("syscall takes at most 3 arguments");
            return;
        }
        /* args were pushed left-to-right; pop in reverse into ebx/ecx/edx */
        if (nargs == 3) { POP_EDX(); POP_ECX(); POP_EBX(); }
        else if (nargs == 2) { POP_ECX(); POP_EBX(); }
        else if (nargs == 1) { POP_EBX(); }
        eb(0xB8); ed(sysn);                 /* mov eax, N */
        eb(0xCD); eb(0x81);                 /* int 0x81   */
        cur_es = 4; cur_pes = 0;
        return;
    }

    /* libc functions use the cdecl convention: the first argument must sit
     * at [esp+4] once the call has pushed the return address. cc pushes
     * arguments left-to-right, which puts arg1 at the HIGHEST address -
     * correct only for a single argument. For 2+ args, reverse the pushed
     * block in place (swap pairs through eax/ecx). All arguments are fully
     * evaluated and on the stack by this point, so no register is live
     * across a call and clobbering eax/ecx is safe. (cc's own functions
     * keep left-to-right pushes; parse_function maps parameter k to
     * [ebp + 8 + 4*(npar-1-k)] to match.) */
    if (libc_func_index(nm) >= 0) {
        if (nargs > 8) { cerror("too many arguments for a libc call"); return; }
        for (int i = 0; i < nargs / 2; i++) {
            int a = 4 * i;
            int b = 4 * (nargs - 1 - i);
            eb(0x8B); eb(0x44); eb(0x24); eb(a);   /* mov eax, [esp+a]   */
            eb(0x8B); eb(0x4C); eb(0x24); eb(b);   /* mov ecx, [esp+b]   */
            eb(0x89); eb(0x44); eb(0x24); eb(b);   /* mov [esp+b], eax   */
            eb(0x89); eb(0x4C); eb(0x24); eb(a);   /* mov [esp+a], ecx   */
        }
        eb(0xE8);
        int p = clen;
        ed(0);
        fix_add(0, p, 3, 0, nm);  /* sec 0 = code, kind 3 = libc call */
        if (nargs > 0) {
            if (4 * nargs <= 127) { eb(0x83); eb(0xC4); eb(4 * nargs); }
            else                  { eb(0x81); eb(0xC4); ed(4 * nargs); }
        }
        cur_es = 4; cur_pes = 0; cur_us = 0;  /* assume int return */
        return;
    }

    struct func *f = fn_get(nm);
    if (!f)
        return;
    emit_call(nm);
    if (nargs > 0) {
        if (4 * nargs <= 127) { eb(0x83); eb(0xC4); eb(4 * nargs); }
        else                  { eb(0x81); eb(0xC4); ed(4 * nargs); }
    }
    cur_es = f->ret_es; cur_pes = 0; cur_us = 0;  /* returns are signed */
}

/* --- primary --- */

static void parse_primary(void)
{
    addr_is_arr = 0;
    addr_ptr = 0;
    addr_elem_us = 0;
    cur_us = 0;                  /* literals/calls default to signed */
    int t = next_tok();
    if (cc_err)
        return;

    if (t == T_NUM) {
        eb(0xB8); ed(tok_val);              /* mov eax, imm32 */
        cur_es = 4; cur_pes = 0;
        addr_valid = 0;
        return;
    }

    if (t == T_STR) {
        if (addr_mode) {
            /* not an lvalue; parse_assign rolls back and re-parses */
            cur_es = 4; cur_pes = 1;
            addr_valid = 0;
            return;
        }
        int off = rod_add(tok_str, tok_slen);
        if (cc_err)
            return;
        eb(0xB8);
        int p = clen;
        ed(0);                              /* mov eax, imm32 */
        fix_add(0, p, 2, off, 0);
        cur_es = 4; cur_pes = 1;
        addr_valid = 0;
        return;
    }

    if (t == P_LPAREN) {
        /* parenthesised expression (a cast like (int)x is handled in
         * parse_unary, where the type keyword is unambiguous) */
        parse_assign();
        if (cc_err)
            return;
        int u = next_tok();
        if (!(u == P_RPAREN)) {
            cerror("expected ')'");
            return;
        }
        addr_valid = 0;
        return;                             /* cur_es/cur_pes propagate */
    }

    if (t == T_ID) {
        char nm[CC_NAME_MAX];
        int i = 0;
        while (tok_name[i] && i < CC_NAME_MAX - 1) {
            nm[i] = tok_name[i];
            i++;
        }
        nm[i] = 0;

        int t2 = next_tok();
        if (t2 == P_LPAREN) {
            do_call(nm);
            addr_valid = 0;
            return;
        }
        unget_tok(t2);

        struct lvar *l = find_lv(nm);
        if (l) {
            /* remember the struct type (if any) so postfix '.' / '->' know it */
            cur_sdef = l->cur_sdef;
            if (l->isarr) {
                emit_local_addr(l);          /* arrays decay to their address */
                cur_es = 4; cur_pes = l->arr_es;
                addr_is_arr = 1;
                addr_elem_us = l->us;        /* element signedness for '[' */
                addr_valid = addr_mode ? 1 : 0;
            } else if (l->cur_sdef >= 0) {
                /* struct variable: eax = the struct's address in BOTH modes;
                 * the '.' postfix adds the field offset and loads/stores. */
                emit_local_addr(l);
                cur_es = 4; cur_pes = 0;
                addr_valid = addr_mode ? 1 : 0;
            } else if (l->pes != 0) {
                if (addr_mode) {
                    /* lvalue use (p = x, p++, &p): p's own slot */
                    emit_local_addr(l);
                    addr_ptr = 1;
                } else {
                    /* value use (*p, p[i], p->field): p's value IS the address */
                    emit_local_load(l->off, l->es, 0);
                }
                cur_es = l->es; cur_pes = l->pes;
                addr_valid = addr_mode ? 1 : 0;
            } else if (addr_mode) {
                emit_local_addr(l);          /* scalar lvalue: its address */
                cur_es = l->es; cur_pes = 0; cur_us = l->us;
                addr_valid = 1;
            } else {
                emit_local_load(l->off, l->es, l->us);
                cur_es = l->es; cur_pes = 0; cur_us = l->us;
                addr_valid = 0;
            }
            return;
        }

        struct gvar *g = find_gv(nm);
        if (g) {
            cur_sdef = -1;  /* globals are not struct variables */
            if (g->isarr) {
                emit_global_addr(g);
                cur_es = 4; cur_pes = g->arr_es;
                addr_is_arr = 1;
                addr_elem_us = g->us;        /* element signedness for '[' */
                addr_valid = addr_mode ? 1 : 0;
            } else if (g->pes != 0) {
                if (addr_mode) {
                    emit_global_addr(g);       /* p's own slot */
                    addr_ptr = 1;
                } else {
                    emit_global_addr(g);
                    emit_load_eax(g->es, 0);   /* p's value (an address) */
                }
                cur_es = g->es; cur_pes = g->pes;
                addr_valid = addr_mode ? 1 : 0;
            } else if (addr_mode) {
                emit_global_addr(g);
                cur_es = g->es; cur_pes = 0; cur_us = g->us;
                addr_valid = 1;
            } else {
                emit_global_addr(g);
                emit_load_eax(g->es, g->us);
                cur_es = g->es; cur_pes = 0; cur_us = g->us;
                addr_valid = 0;
            }
            return;
        }

        cerror("undefined identifier");
        addr_valid = 0;
        return;
    }

    cerror("expected an expression");
    addr_valid = 0;
}

/* --- ++/-- : eax holds the operand's address; es is its size --- */
static void emit_incdec(int es, int us, int is_plus, int prefix)
{
    PUSH_EAX();                          /* [addr] */
    emit_load_ecx(es, us);               /* ecx = old value */
    if (!prefix)
        PUSH_ECX();                      /* postfix: keep old for result */
    if (is_plus) { eb(0x83); eb(0xC1); eb(0x01); }   /* add ecx, 1 */
    else         { eb(0x83); eb(0xE9); eb(0x01); }   /* sub ecx, 1 */
    if (prefix) {
        POP_EDX();                       /* edx = addr */
        eb(0x89); eb(0xC8);              /* mov eax, ecx (new) */
        emit_store_edx(es);              /* [addr] = new; eax = result */
    } else {
        /* postfix: stack is [old, addr] (old pushed last, so it is on top).
         * Pop old into eax (the expression result) and addr into edx, then
         * store new (ecx) through edx with mov [edx],ecx - this writes the
         * new value to the address WITHOUT clobbering either the address or
         * the old result. (The previous code popped addr into eax then did
         * mov eax,ecx, which overwrote the address and stored through the
         * new value - writing to address <new> instead of <addr>.) */
        POP_EAX();                       /* eax = old (result) */
        POP_EDX();                       /* edx = addr */
        if (es == 1) { eb(0x88); eb(0x0A); }   /* mov [edx], cl */
        else         { eb(0x89); eb(0x0A); }   /* mov [edx], ecx */
    }
}

/* --- array/pointer indexing: '[' already consumed, eax = base address --- */
static void parse_index_tail(void)
{
    int pes = cur_pes;
    int eus = addr_elem_us;    /* capture before the index parse resets it */
    addr_is_arr = 0;
    if (pes == 0) {
        cerror("value is not an array or pointer");
        return;
    }
    if (addr_ptr) {                      /* base is a pointer slot: load it */
        eb(0x8B); eb(0x00);              /* mov eax,[eax] (4-byte address) */
        addr_ptr = 0;
    }
    PUSH_EAX();                          /* save base address */
    parse_assign();                      /* index -> eax */
    if (cc_err)
        return;
    int t = next_tok();
    if (!(t == P_RBRACK)) {
        cerror("expected ']'");
        return;
    }
    if (pes == 4) { eb(0x01); eb(0xC0); eb(0x01); eb(0xC0); }  /* idx *= 4 */
    POP_ECX();                          /* ecx = base */
    eb(0x01); eb(0xC8);                 /* add eax, ecx -> base+idx*pes */
    if (!addr_mode)
        emit_load_eax(pes, eus);        /* load the element */
    cur_es = pes; cur_pes = 0; cur_us = eus;
    addr_valid = addr_mode ? 1 : 0;
}

/* --- postfix: primary, then [index]* and ++/-- --- */
static void parse_postfix(void)
{
    int svp, svl;
    lexer_save(&svp, &svl);
    int svclen = clen, svnfx = nfx;

    parse_primary();
    if (cc_err)
        return;

    for (;;) {
        int t = next_tok();
        if (t == P_LBRACK) {
            parse_index_tail();
            if (cc_err)
                return;
            continue;
        }
        if (t == P_ARROW) {
            cerror("'->' requires a struct pointer, which this compiler does not support yet; use '.'");
            return;
        }
        if (t == P_DOT) {
            /* direct member access: s.field. parse_primary left the struct's
             * ADDRESS in eax (lea) in both modes; add the field offset, then
             * load the field value unless we are building an lvalue. */
            int field_t = next_tok();
            if (field_t != T_ID) { cerror("expected field name after '.'"); return; }
            char fname[CC_NAME_MAX];
            int j = 0;
            while (tok_name[j] && j < CC_NAME_MAX - 1) { fname[j] = tok_name[j]; j++; }
            fname[j] = 0;
            if (cur_sdef < 0) { cerror("'.' requires a struct variable"); return; }
            struct sdef *sd = &sdefs[cur_sdef];
            int off = -1, fes = 4, fpes = 0, fus = 0;
            for (int k = 0; k < sd->nfields; k++) {
                if (ucmp(sd->fields[k].name, fname) == 0) {
                    off = sd->fields[k].off;
                    fes = sd->fields[k].es;
                    fpes = sd->fields[k].pes;
                    fus = sd->fields[k].us;
                    break;
                }
            }
            if (off < 0) { cerror("unknown struct field"); return; }
            if (off != 0) {
                if (off <= 127) { eb(0x83); eb(0xC0); eb(off); }  /* add eax, imm8 */
                else            { eb(0x05); ed(off); }             /* add eax, imm32 */
            }
            if (!addr_mode)
                emit_load_eax(fes, fus);      /* value use: load the field */
            cur_es = fes; cur_pes = fpes; cur_us = fus;
            addr_valid = addr_mode ? 1 : 0;
            continue;
        }
        if (t == P_PLUSPLUS || t == P_MINUSMINUS) {
            if (addr_mode) {
                addr_valid = 0;          /* ++/-- results are not lvalues */
                return;
            }
            /* re-parse the operand in addr_mode to reach its address */
            lexer_restore(svp, svl);
            clen = svclen;
            nfx = svnfx;
            addr_mode = 1;
            parse_primary();
            if (!cc_err) {
                for (;;) {
                    int u = next_tok();
                    if (u == P_LBRACK) {
                        parse_index_tail();
                        if (cc_err)
                            break;
                        continue;
                    }
                    break;               /* u is the ++/--; leave consumed */
                }
            }
            addr_mode = 0;
            if (cc_err || !addr_valid) {
                cerror("operator cannot be applied to this expression");
                return;
            }
            emit_incdec(cur_es, cur_us, t == P_PLUSPLUS, 0);
            return;
        }
        unget_tok(t);
        break;
    }
}

/* --- unary: cast, ! ~ - + * & prefix ++/--, else a postfix expression --- */
static void parse_unary(void)
{
    if (cc_err)
        return;
    int svp, svl;
    lexer_save(&svp, &svl);
    int svclen = clen, svnfx = nfx;

    int t = next_tok();
    if (cc_err)
        return;

    if (t == P_LPAREN) {
        int t2 = next_tok();
        if (t2 == K_INT || t2 == K_CHAR || t2 == K_VOID || t2 == K_UNSIGNED) {
            int base_es, stars, us;
            if (!parse_type_from(t2, &base_es, &stars, &us))
                return;
            if (base_es == 0) {
                cerror("cannot cast to void");
                return;
            }
            int sav = addr_mode;
            addr_mode = 0;
            parse_unary();               /* the operand is a value */
            addr_mode = sav;
            if (cc_err)
                return;
            if (stars > 0) { cur_es = 4; cur_pes = base_es; cur_us = 0; }
            else           { cur_es = base_es; cur_pes = 0; cur_us = us; }
            addr_valid = 0;
            return;
        }
        /* not a cast: a parenthesised expression */
        lexer_restore(svp, svl);
        clen = svclen;
        nfx = svnfx;
        parse_postfix();
        return;
    }

    if (t == P_BANG) {
        parse_unary();
        if (cc_err)
            return;
        eb(0x85); eb(0xC0);                    /* test eax, eax */
        eb(0x0F); eb(0x95); eb(0xC1);          /* setne cl */
        eb(0x0F); eb(0xB6); eb(0xC1);          /* movzx eax, cl */
        cur_es = 4; cur_pes = 0; cur_us = 0;   /* result is a signed int */
        addr_valid = 0;
        return;
    }

    if (t == P_MINUS) {
        parse_unary();
        if (cc_err)
            return;
        eb(0xF7); eb(0xD8);                    /* neg eax */
        cur_pes = 0;
        addr_valid = 0;
        return;
    }

    if (t == P_TILDE) {
        parse_unary();
        if (cc_err)
            return;
        eb(0xF7); eb(0xD0);                    /* not eax */
        cur_es = 4; cur_pes = 0;
        addr_valid = 0;
        return;
    }

    if (t == P_PLUS) {
        parse_unary();
        addr_valid = 0;
        return;                                /* unary + is a no-op */
    }

    if (t == P_STAR) {
        if (addr_mode) {
            int sav = addr_mode;
            addr_mode = 0;
            parse_unary();                     /* operand value = address */
            addr_mode = sav;
            if (cc_err)
                return;
            int pes = cur_pes;
            if (pes == 0) {
                cerror("value is not a pointer");
                return;
            }
            cur_es = pes; cur_pes = 0;
            addr_valid = 1;
            addr_is_arr = 0;
            return;
        }
        parse_unary();
        if (cc_err)
            return;
        int pes = cur_pes;
        if (pes == 0) {
            cerror("value is not a pointer");
            return;
        }
        emit_load_eax(pes, 0);         /* pointees are treated as signed */
        cur_es = pes; cur_pes = 0; cur_us = 0;
        addr_valid = 0;
        return;
    }

    if (t == P_AMP) {
        int sav = addr_mode;
        addr_mode = 1;
        parse_unary();                         /* operand as lvalue */
        addr_mode = sav;
        if (cc_err || !addr_valid) {
            cerror("cannot take the address of this expression");
            return;
        }
        int pointee = addr_is_arr ? cur_pes : cur_es;
        cur_es = 4; cur_pes = pointee; cur_us = 0;  /* pointers are signed */
        addr_valid = 0;
        return;
    }

    if (t == P_PLUSPLUS || t == P_MINUSMINUS) {
        if (addr_mode) {
            addr_valid = 0;              /* ++/-- results are not lvalues */
            return;
        }
        addr_mode = 1;
        parse_unary();                         /* operand as lvalue */
        addr_mode = 0;
        if (cc_err || !addr_valid) {
            cerror("operator cannot be applied to this expression");
            return;
        }
        emit_incdec(cur_es, cur_us, t == P_PLUSPLUS, 1);
        cur_pes = 0;
        addr_valid = 0;
        return;
    }

    /* not a unary operator: it starts a postfix expression */
    lexer_restore(svp, svl);
    clen = svclen;
    nfx = svnfx;
    parse_postfix();
}

/* --- binary levels --- */

/* push left, parse right via sub, then eax=left ecx=right */
static int bin_setup(void (*sub)(void))
{
    PUSH_EAX();
    sub();
    if (cc_err)
        return 0;
    POP_ECX();
    XCHG_EAX_CX();
    return 1;
}

static void parse_mul(void)
{
    parse_unary();
    if (cc_err)
        return;
    for (;;) {
        int t = next_tok();
        if (!(t == P_STAR || t == P_SLASH || t == P_PCT)) {
            unget_tok(t);
            break;
        }
        int lus = cur_us;
        if (!bin_setup(parse_unary))
            return;
        if ((t == P_SLASH || t == P_PCT) && (lus | cur_us)) {
            cerror("'/' and '%' are signed-only in this compiler");
            return;
        }
        emit_binop(t);
        cur_es = 4; cur_pes = 0; cur_us = lus | cur_us;
    }
}

static void parse_add(void)
{
    parse_mul();
    if (cc_err)
        return;
    for (;;) {
        int t = next_tok();
        if (!(t == P_PLUS || t == P_MINUS)) {
            unget_tok(t);
            break;
        }
        int lus = cur_us;
        if (!bin_setup(parse_mul))
            return;
        emit_binop(t);
        cur_es = 4; cur_pes = 0; cur_us = lus | cur_us;
    }
}

static void parse_shift(void)
{
    parse_add();
    if (cc_err)
        return;
    for (;;) {
        int t = next_tok();
        if (!(t == P_SHL || t == P_SHR)) {
            unget_tok(t);
            break;
        }
        int lus = cur_us;                 /* the left operand decides */
        if (!bin_setup(parse_add))
            return;
        if (t == P_SHL)      { eb(0xD3); eb(0xE0); }   /* shl eax, cl */
        else if (lus)        { eb(0xD3); eb(0xE8); }   /* shr eax, cl */
        else                 { eb(0xD3); eb(0xF8); }   /* sar eax, cl */
        cur_es = 4; cur_pes = 0; cur_us = lus | cur_us;
    }
}

static void parse_rel(void)
{
    parse_shift();
    if (cc_err)
        return;
    for (;;) {
        int t = next_tok();
        int setop = 0;
        if (t == P_LT)      setop = 0x9C;
        else if (t == P_GT) setop = 0x9F;
        else if (t == P_LE) setop = 0x9E;
        else if (t == P_GE) setop = 0x9D;
        if (setop == 0) {
            unget_tok(t);
            break;
        }
        int lus = cur_us;
        if (!bin_setup(parse_shift))
            return;
        if (lus | cur_us) {               /* unsigned: use the unsigned cc */
            if (t == P_LT)      setop = 0x92;   /* setb  */
            else if (t == P_GT) setop = 0x97;   /* seta  */
            else if (t == P_LE) setop = 0x82;   /* setbe */
            else                setop = 0x86;   /* setae */
        }
        emit_cmp_setcc(setop);
        cur_es = 4; cur_pes = 0; cur_us = 0;    /* comparisons yield int */
    }
}

static void parse_eq(void)
{
    parse_rel();
    if (cc_err)
        return;
    for (;;) {
        int t = next_tok();
        int setop = 0;
        if (t == P_EQ)      setop = 0x94;
        else if (t == P_NE) setop = 0x95;
        if (setop == 0) {
            unget_tok(t);
            break;
        }
        if (!bin_setup(parse_rel))
            return;
        emit_cmp_setcc(setop);            /* equality: signedness-agnostic */
        cur_es = 4; cur_pes = 0; cur_us = 0;
    }
}

static void parse_band(void)
{
    parse_eq();
    if (cc_err)
        return;
    for (;;) {
        int t = next_tok();
        if (t != P_AMP) {
            unget_tok(t);
            break;
        }
        int lus = cur_us;
        if (!bin_setup(parse_eq))
            return;
        emit_binop(P_AMP);
        cur_es = 4; cur_pes = 0; cur_us = lus | cur_us;
    }
}

static void parse_bxor(void)
{
    parse_band();
    if (cc_err)
        return;
    for (;;) {
        int t = next_tok();
        if (t != P_CARET) {
            unget_tok(t);
            break;
        }
        int lus = cur_us;
        if (!bin_setup(parse_band))
            return;
        emit_binop(P_CARET);
        cur_es = 4; cur_pes = 0; cur_us = lus | cur_us;
    }
}

static void parse_bor(void)
{
    parse_bxor();
    if (cc_err)
        return;
    for (;;) {
        int t = next_tok();
        if (t != P_PIPE) {
            unget_tok(t);
            break;
        }
        int lus = cur_us;
        if (!bin_setup(parse_bxor))
            return;
        emit_binop(P_PIPE);
        cur_es = 4; cur_pes = 0; cur_us = lus | cur_us;
    }
}

/* --- short-circuit && and || (results normalised to 0/1) --- */

static void parse_land(void)
{
    parse_bor();
    if (cc_err)
        return;
    int t = next_tok();
    if (t != P_ANDAND) {
        unget_tok(t);
        return;
    }
    int p1 = emit_test_jcc(0x84);       /* jz Lfalse if left == 0 */
    parse_land();                        /* right operand */
    if (cc_err)
        return;
    int p2 = emit_test_jcc(0x84);       /* jz Lfalse if right == 0 */
    eb(0xB8); ed(1);                     /* mov eax, 1 */
    int pj = emit_jmp();
    patch_jump(p1, clen);                /* Lfalse: */
    patch_jump(p2, clen);
    eb(0x31); eb(0xC0);                  /* xor eax, eax */
    patch_jump(pj, clen);                /* Lend: */
    cur_es = 4; cur_pes = 0; cur_us = 0;
}

static void parse_lor(void)
{
    parse_land();
    if (cc_err)
        return;
    int t = next_tok();
    if (t != P_OROR) {
        unget_tok(t);
        return;
    }
    int p1 = emit_test_jcc(0x85);       /* jnz Ltrue if left != 0 */
    parse_lor();                          /* right operand */
    if (cc_err)
        return;
    int p2 = emit_test_jcc(0x84);       /* jz Lfalse if right == 0 */
    eb(0xB8); ed(1);                     /* mov eax, 1 */
    int pj = emit_jmp();
    patch_jump(p2, clen);                /* Lfalse: */
    eb(0x31); eb(0xC0);                  /* xor eax, eax */
    int pj2 = emit_jmp();
    patch_jump(p1, clen);                /* Ltrue: */
    eb(0xB8); ed(1);                     /* mov eax, 1 */
    patch_jump(pj, clen);                /* Lend: */
    patch_jump(pj2, clen);
    cur_es = 4; cur_pes = 0; cur_us = 0;
}

/* --- ternary ?: --- */

static void parse_cond(void)
{
    parse_lor();
    if (cc_err)
        return;
    int t = next_tok();
    if (t != P_QUEST) {
        unget_tok(t);
        return;
    }
    int pjz = emit_test_jcc(0x84);      /* jz Lfalse */
    parse_expr();                         /* true branch */
    int es_t = cur_es, pes_t = cur_pes, us_t = cur_us;
    if (cc_err)
        return;
    int pj = emit_jmp();
    patch_jump(pjz, clen);               /* Lfalse: */
    int pc = next_tok();
    if (pc != P_COLON) { cerror("expected ':' in conditional expression"); return; }
    parse_cond();                         /* false branch */
    patch_jump(pj, clen);                /* Lend: */
    cur_es = es_t; cur_pes = pes_t; cur_us = us_t | cur_us;
}

/* --- assignment --- */

static void do_assign_store(int op)
{
    int es = cur_es;                     /* LHS element size */
    int us = cur_us;                     /* LHS signedness */
    if ((op == P_SLASHEQ || op == P_PCTEQ) && us) {
        cerror("'/=' and '%=' are signed-only in this compiler");
        return;
    }
    addr_ptr = 0;                        /* eax is the target address */
    PUSH_EAX();                          /* [addr] */
    if (op == P_ASSIGN) {
        parse_assign();                  /* RHS (right-assoc) */
        if (cc_err)
            return;
        POP_ECX();                       /* ecx = addr */
        emit_store_ecx(es);              /* [addr] = eax */
        cur_us = us;                     /* the result has the LHS type */
        return;                          /* cur_es/cur_pes = LHS type */
    }
    /* compound: += -= *= /= %=
     * The RHS may contain a call, and calls clobber ecx/edx (the callee
     * uses them freely - there is no callee-saved convention here). So the
     * LHS value must not sit in ecx across parse_assign(); push it and
     * restore it afterwards. Stack at entry: [addr]; after the push:
     * [addr, lhs]. parse_assign() is stack-neutral, so popping restores
     * lhs then addr in that order. */
    emit_load_ecx(es, us);               /* ecx = LHS value */
    PUSH_ECX();                          /* [addr, lhs] - survives the RHS */
    parse_assign();                      /* eax = RHS */
    if (cc_err)
        return;
    POP_ECX();                           /* ecx = LHS value (restored) */
    int res_eax = 0;
    if (op == P_PLUSEQ)      { eb(0x01); eb(0xC1); }              /* add ecx,eax */
    else if (op == P_MINEQ)  { eb(0x29); eb(0xC1); }              /* sub ecx,eax */
    else if (op == P_STAREQ) { eb(0x0F); eb(0xAF); eb(0xC8); }    /* imul ecx,eax */
    else {
        eb(0x91);                         /* xchg eax, ecx */
        eb(0x31); eb(0xD2);               /* xor edx, edx */
        eb(0xF7); eb(0xF9);               /* idiv ecx */
        res_eax = 1;
        if (op == P_PCTEQ) { eb(0x89); eb(0xD0); }   /* mov eax, edx */
    }
    POP_EDX();                           /* edx = addr */
    if (res_eax) {
        if (es == 1) { eb(0x88); eb(0x02); }   /* mov [edx], al */
        else         { eb(0x89); eb(0x02); }   /* mov [edx], eax */
    } else {
        if (es == 1) { eb(0x88); eb(0x0A); }   /* mov [edx], cl */
        else         { eb(0x89); eb(0x0A); }   /* mov [edx], ecx */
    }
    cur_us = us;                         /* the result has the LHS type */
}

static void parse_assign(void)
{
    if (cc_err)
        return;
    int saved_am = addr_mode;
    int svp, svl;
    lexer_save(&svp, &svl);
    int svclen = clen, svnfx = nfx;

    addr_mode = 1;
    parse_unary();                       /* speculate the LHS as an lvalue */
    addr_mode = 0;
    if (cc_err) {
        addr_mode = saved_am;
        return;
    }

    int t = next_tok();
    if (t == P_ASSIGN || t == P_PLUSEQ || t == P_MINEQ ||
        t == P_STAREQ || t == P_SLASHEQ || t == P_PCTEQ) {
        if (!addr_valid) {
            cerror("left side of assignment is not a variable");
            addr_mode = saved_am;
            return;
        }
        do_assign_store(t);
        addr_mode = saved_am;
        return;
    }

    /* not an assignment: roll back and parse as a general expression */
    lexer_restore(svp, svl);
    clen = svclen;
    nfx = svnfx;
    parse_cond();
    addr_mode = saved_am;
}

static void parse_expr(void)
{
    parse_assign();
}/* ------------------------------------------------------------------ */
/* statements, declarations, functions                                  */
/* ------------------------------------------------------------------ */

static void parse_stmt(void);
static void parse_block_inner(void);
static void parse_function(const char *nm, int ret_es, int stars);
static void parse_global(int base_es, int stars, int us);

/* allocate a local slot below ebp; returns its (negative) offset */
static int alloc_local(int bytes)
{
    if (bytes < 1) bytes = 1;
    frame_used += bytes;
    frame_used = (frame_used + 3) & ~3;
    return -frame_used;
}

/* lea eax, [ebp+off] */
static void emit_lea_off(int off)
{
    if (off >= -128 && off <= 127) { eb(0x8D); eb(0x45); eb(off); }
    else                            { eb(0x8D); eb(0x85); ed(off); }
}

/* local char[] = "literal": run-time byte-copy loop */
static void emit_str_init_local(int off, int rod_idx, int len)
{
    emit_lea_off(off);                   /* eax = dest           */
    eb(0xB9); ed(len);                   /* mov ecx, len         */
    eb(0x89); eb(0xC2);                  /* mov edx, eax (dest)  */
    eb(0xB8);
    int p = clen;
    ed(0);                              /* mov eax, imm32 (src) */
    fix_add(0, p, 2, rod_idx, 0);
    int top = clen;
    eb(0x8A); eb(0x00);                  /* mov al, [eax]        */
    eb(0x88); eb(0x02);                  /* mov [edx], al        */
    eb(0x83); eb(0xC0); eb(0x01);        /* add eax, 1           */
    eb(0x83); eb(0xC2); eb(0x01);        /* add edx, 1           */
    eb(0x83); eb(0xE9); eb(0x01);        /* sub ecx, 1           */
    eb(0x0F); eb(0x85);                  /* jnz top              */
    int jp = clen;
    ed(0);
    patch32(0, jp, top - jp - 4);
}

/* A local declaration; base_es/stars/us from the type keyword.
 * Consumes the declarator list through the final ';'. */
static void parse_local_decl(int base_es, int stars, int us)
{
    for (;;) {
        int t = next_tok();
        if (t != T_ID) { cerror("expected a name in declaration"); return; }
        char nm[CC_NAME_MAX];
        int i = 0;
        while (tok_name[i] && i < CC_NAME_MAX - 1) { nm[i] = tok_name[i]; i++; }
        nm[i] = 0;
        if (find_lv(nm)) { cerror("duplicate local variable"); return; }
        if (nlv >= CC_MAX_LV) { cerror("too many local variables"); return; }

        struct lvar *v = &lv[nlv++];
        ucopy(v->name, nm, CC_NAME_MAX - 1);
        v->name[CC_NAME_MAX - 1] = 0;
        v->cur_sdef = -1;
        int es, pes;
        if (stars > 0) { es = 4; pes = (stars == 1 ? base_es : 4); }
        else           { es = base_es; pes = 0; }
        v->es = es; v->pes = pes; v->us = us; v->arr_us = us;
        v->isarr = 0; v->arr_es = 0; v->bytes = 0;

        int t2 = next_tok();
        if (t2 == P_LBRACK) {
            int t3 = next_tok();
            if (t3 != T_NUM) { cerror("array size must be a constant"); return; }
            int sz = tok_val;
            t3 = next_tok();
            if (t3 != P_RBRACK) { cerror("expected ']'"); return; }
            if (sz <= 0 || sz > 16384) { cerror("bad array size"); return; }
            v->isarr = 1;
            v->arr_es = (stars > 0 ? 4 : base_es);
            v->bytes = sz * v->arr_es;
            v->off = alloc_local(v->bytes);
        } else {
            v->off = alloc_local(es);
        }

        if (t2 == P_ASSIGN) {
            int t4 = next_tok();
            if (t4 == T_STR) {
                int idx = rod_add(tok_str, tok_slen);
                if (cc_err) return;
                if (v->isarr && v->arr_es == 1) {
                    emit_str_init_local(v->off, idx, tok_slen + 1);
                } else {
                    eb(0xB8);
                    int p = clen;
                    ed(0);
                    fix_add(0, p, 2, idx, 0);
                    emit_local_store(v->off, 4);
                }
            } else {
                unget_tok(t4);
                parse_assign();
                if (cc_err) return;
                if (v->isarr) { cerror("array initializer not supported"); return; }
                emit_local_store(v->off, v->es);
            }
        }

        if (t2 == P_SEMI) return;
        if (t2 == P_COMMA) continue;
        int t5 = next_tok();
        if (t5 == P_COMMA) continue;
        if (t5 != P_SEMI) { cerror("expected ';' or ',' in declaration"); return; }
        return;
    }
}

/* '{' already consumed; parse statements until '}', popping block locals. */
static void parse_block_inner(void)
{
    int nlv0 = nlv;
    for (;;) {
        int t = next_tok();
        if (cc_err) { nlv = nlv0; return; }
        if (t == P_RBRACE) { nlv = nlv0; return; }
        if (t == P_EOF)    { cerror("unexpected end of file in block"); nlv = nlv0; return; }
        unget_tok(t);
        parse_stmt();
        if (cc_err) { nlv = nlv0; return; }
    }
}

/* one statement */
static void parse_stmt(void)
{
    int t = next_tok();
    if (cc_err) return;

    if (t == P_LBRACE) { parse_block_inner(); return; }
    if (t == P_SEMI)   return;                       /* empty statement */

    if (t == K_IF) {
        int t2 = next_tok();
        if (t2 != P_LPAREN) { cerror("expected '(' after if"); return; }
        parse_assign();
        if (cc_err) return;
        int t3 = next_tok();
        if (t3 != P_RPAREN) { cerror("expected ')'"); return; }
        int pjz = emit_test_jcc(0x84);               /* jz Lelse */
        parse_stmt();
        if (cc_err) return;
        int t4 = next_tok();
        if (t4 == K_ELSE) {
            int pj = emit_jmp();
            patch_jump(pjz, clen);                   /* Lelse: */
            parse_stmt();
            if (cc_err) return;
            patch_jump(pj, clen);                    /* Lend: */
        } else {
            patch_jump(pjz, clen);
            unget_tok(t4);
        }
        return;
    }

    if (t == K_WHILE) {
        int t2 = next_tok();
        if (t2 != P_LPAREN) { cerror("expected '(' after while"); return; }
        int top = clen;
        parse_assign();
        if (cc_err) return;
        int t3 = next_tok();
        if (t3 != P_RPAREN) { cerror("expected ')'"); return; }
        int pjz = emit_test_jcc(0x84);               /* jz Lexit */
        int saved = nlp;
        if (nlp >= CC_MAX_NEST) { cerror("too many nested loops"); return; }
        lp[nlp].nbrk = 0; lp[nlp].ncont = 0; nlp++;
        parse_stmt();
        if (cc_err) { nlp = saved; return; }
        int pj = emit_jmp();
        patch_jump(pj, top);
        patch_jump(pjz, clen);                       /* Lexit: */
        for (int i = 0; i < lp[saved].nbrk; i++)
            patch_jump(lp[saved].brk[i], clen);
        for (int i = 0; i < lp[saved].ncont; i++)
            patch_jump(lp[saved].cont[i], top);
        nlp = saved;
        return;
    }

    if (t == K_DO) {
        int top = clen;
        int saved = nlp;
        if (nlp >= CC_MAX_NEST) { cerror("too many nested loops"); return; }
        lp[nlp].nbrk = 0; lp[nlp].ncont = 0; nlp++;
        parse_stmt();
        if (cc_err) { nlp = saved; return; }
        int cond_start = clen;
        int t2 = next_tok();
        if (t2 != K_WHILE) { cerror("expected 'while'"); nlp = saved; return; }
        int t3 = next_tok();
        if (t3 != P_LPAREN) { cerror("expected '('"); nlp = saved; return; }
        parse_assign();
        if (cc_err) { nlp = saved; return; }
        int t4 = next_tok();
        if (t4 != P_RPAREN) { cerror("expected ')'"); nlp = saved; return; }
        int t5 = next_tok();
        if (t5 != P_SEMI) { cerror("expected ';'"); nlp = saved; return; }
        int pjnz = emit_test_jcc(0x85);              /* jnz top */
        patch_jump(pjnz, top);
        for (int i = 0; i < lp[saved].nbrk; i++)
            patch_jump(lp[saved].brk[i], clen);
        for (int i = 0; i < lp[saved].ncont; i++)
            patch_jump(lp[saved].cont[i], cond_start);
        nlp = saved;
        return;
    }

    if (t == K_FOR) {
        int t2 = next_tok();
        if (t2 != P_LPAREN) { cerror("expected '(' after for"); return; }
        /* init */
        int t3 = next_tok();
        if (t3 == P_SEMI) {
            /* empty */
        } else if (t3 == K_INT || t3 == K_CHAR || t3 == K_VOID || t3 == K_UNSIGNED) {
            int base_es, stars, us;
            if (!parse_type_from(t3, &base_es, &stars, &us)) return;
            parse_local_decl(base_es, stars, us);    /* consumes ';' */
            if (cc_err) return;
        } else {
            unget_tok(t3);
            parse_assign();
            if (cc_err) return;
            int tb = next_tok();
            if (tb != P_SEMI) { cerror("expected ';'"); return; }
        }
        int top = clen;
        int pjz = -1;
        int t5 = next_tok();
        if (t5 == P_SEMI) {
            /* no condition: infinite */
        } else {
            unget_tok(t5);
            parse_assign();
            if (cc_err) return;
            int t6 = next_tok();
            if (t6 != P_SEMI) { cerror("expected ';'"); return; }
            pjz = emit_test_jcc(0x84);
        }
        int pbody = -1;
        eb(0xE9); pbody = clen; ed(0);               /* jmp body_start */
        /* step (parsed here, jumped over) */
        int step_pos = -1;
        int t7 = next_tok();
        if (t7 != P_RPAREN) {
            step_pos = clen;
            unget_tok(t7);
            parse_assign();
            if (cc_err) return;
            int t8 = next_tok();
            if (t8 != P_RPAREN) { cerror("expected ')'"); return; }
        }
        if (step_pos >= 0) {
            eb(0xE9);
            int ptop = clen; ed(0);      /* ptop = disp field (after opcode) */
            patch_jump(ptop, top);
        }
        int body_start = clen;
        int loop_back = (pjz >= 0) ? top : body_start;
        int saved = nlp;
        if (nlp >= CC_MAX_NEST) { cerror("too many nested loops"); return; }
        lp[nlp].nbrk = 0; lp[nlp].ncont = 0; nlp++;
        parse_stmt();
        if (cc_err) { nlp = saved; return; }
        eb(0xE9);
        int pbl = clen; ed(0);           /* pbl = disp field (after opcode) */
        patch_jump(pbl, (step_pos >= 0) ? step_pos : loop_back);
        int exitp = clen;
        if (pjz >= 0) patch_jump(pjz, exitp);
        patch_jump(pbody, body_start);
        for (int i = 0; i < lp[saved].nbrk; i++)
            patch_jump(lp[saved].brk[i], exitp);
        int cont_t = (step_pos >= 0) ? step_pos : loop_back;
        for (int i = 0; i < lp[saved].ncont; i++)
            patch_jump(lp[saved].cont[i], cont_t);
        nlp = saved;
        return;
    }

    if (t == K_RETURN) {
        int t2 = next_tok();
        if (t2 != P_SEMI) {
            unget_tok(t2);
            parse_assign();
            if (cc_err) return;
        }
        eb(0x89); eb(0xEC);                 /* mov esp, ebp */
        eb(0x5D);                           /* pop ebp      */
        eb(0xC3);                           /* ret          */
        int t3 = next_tok();
        if (t3 != P_SEMI) { cerror("expected ';' after return"); return; }
        return;
    }

    if (t == K_BREAK) {
        int t2 = next_tok();
        if (t2 != P_SEMI) { cerror("expected ';' after break"); return; }
        if (nlp == 0) { cerror("break outside a loop"); return; }
        eb(0xE9); int p = clen; ed(0);
        struct loopctx *L = &lp[nlp - 1];
        if (L->nbrk >= CC_MAX_PATCH) { cerror("too many break statements"); return; }
        L->brk[L->nbrk++] = p;
        return;
    }

    if (t == K_CONTINUE) {
        int t2 = next_tok();
        if (t2 != P_SEMI) { cerror("expected ';' after continue"); return; }
        if (nlp == 0) { cerror("continue outside a loop"); return; }
        eb(0xE9); int p = clen; ed(0);
        struct loopctx *L = &lp[nlp - 1];
        if (L->ncont >= CC_MAX_PATCH) { cerror("too many continue statements"); return; }
        L->cont[L->ncont++] = p;
        return;
    }

    if (t == K_STRUCT) {
        /* struct variable declaration: struct NAME var; */
        int nt = next_tok();
        if (nt != T_ID) { cerror("expected struct name"); return; }
        char snm[CC_NAME_MAX];
        int i = 0;
        while (tok_name[i] && i < CC_NAME_MAX - 1) { snm[i] = tok_name[i]; i++; }
        snm[i] = 0;
        struct sdef *sd = find_sdef(snm);
        if (!sd) { cerror("unknown struct type"); return; }
        int vt = next_tok();
        if (vt != T_ID) { cerror("expected variable name"); return; }
        char vnm[CC_NAME_MAX];
        int j = 0;
        while (tok_name[j] && j < CC_NAME_MAX - 1) { vnm[j] = tok_name[j]; j++; }
        vnm[j] = 0;
        if (find_lv(vnm)) { cerror("duplicate local variable"); return; }
        if (nlv >= CC_MAX_LV) { cerror("too many local variables"); return; }
        struct lvar *v = &lv[nlv++];
        ucopy(v->name, vnm, CC_NAME_MAX - 1);
        v->name[CC_NAME_MAX - 1] = 0;
        v->es = 4;   /* the struct itself is not a scalar value */
        v->pes = 0;
        v->us = 0;
        v->arr_us = 0;
        v->isarr = 0;
        v->arr_es = 0;
        v->bytes = sd->size;
        v->off = alloc_local(sd->size);
        v->cur_sdef = (int)(sd - sdefs);  /* remember which struct */
        int st = next_tok();
        if (st != P_SEMI) { cerror("expected ';' after struct variable"); return; }
        return;
    }

    if (t == K_INT || t == K_CHAR || t == K_VOID || t == K_UNSIGNED) {
        int base_es, stars, us;
        if (!parse_type_from(t, &base_es, &stars, &us)) return;
        parse_local_decl(base_es, stars, us);
        return;
    }

    /* expression statement */
    unget_tok(t);
    parse_assign();
    if (cc_err) return;
    int t2 = next_tok();
    if (t2 != P_SEMI) { cerror("expected ';'"); return; }
}/* a function definition: ret_es from the type, '(' already consumed */
static void parse_function(const char *nm, int ret_es_base, int stars)
{
    if (stars > 0) { cerror("functions cannot return pointers"); return; }
    struct func *f = fn_get(nm);
    if (!f) return;
    if (f->code_off >= 0) { cerror("duplicate function definition"); return; }
    f->ret_es = ret_es_base;

    int nlv0 = nlv;
    frame_used = 0;

    /* parameters */
    int t = next_tok();
    if (t != P_RPAREN) {
        unget_tok(t);
        for (;;) {
            int pt = next_tok();
            int base_es, stars2, pus;
            if (!parse_type_from(pt, &base_es, &stars2, &pus)) {
                nlv = nlv0; frame_used = 0; return;
            }
            int nt = next_tok();
            if (nt != T_ID) { cerror("expected a parameter name"); nlv = nlv0; frame_used = 0; return; }
            char pn[CC_NAME_MAX];
            int i = 0;
            while (tok_name[i] && i < CC_NAME_MAX - 1) { pn[i] = tok_name[i]; i++; }
            pn[i] = 0;
            if (f->npar >= 8) { cerror("too many parameters"); nlv = nlv0; frame_used = 0; return; }
            int es, pes;
            if (stars2 > 0) { es = 4; pes = (stars2 == 1 ? base_es : 4); }
            else            { es = base_es; pes = 0; }
            if (nlv >= CC_MAX_LV) { cerror("too many locals"); nlv = nlv0; frame_used = 0; return; }
            struct lvar *v = &lv[nlv++];
            ucopy(v->name, pn, CC_NAME_MAX - 1); v->name[CC_NAME_MAX - 1] = 0;
            v->es = es; v->pes = pes; v->us = pus; v->arr_us = 0;
            v->isarr = 0; v->arr_es = 0; v->bytes = 0;
            v->cur_sdef = -1;
            v->off = 8 + 4 * f->npar;          /* [ebp+8], [ebp+12], ... */
            f->par_es[f->npar] = es; f->par_pes[f->npar] = pes;
            f->npar++;
            int ct = next_tok();
            if (ct == P_COMMA) continue;
            if (ct == P_RPAREN) break;
            cerror("expected ',' or ')' in parameter list");
            nlv = nlv0; frame_used = 0; return;
        }
    }

    /* do_call pushes arguments left-to-right, so the FIRST parameter ends up
     * highest in the frame (furthest from ebp). Re-map parameter k (0-based,
     * in source order) to [ebp + 8 + 4*(npar-1-k)]; the last parameter is the
     * one pushed last and sits at [ebp+8]. */
    for (int k = 0; k < f->npar; k++)
        lv[nlv0 + k].off = 8 + 4 * (f->npar - 1 - k);

    /* prologue */
    f->code_off = clen;
    eb(0x55);                     /* push ebp        */
    eb(0x89); eb(0xE5);           /* mov ebp, esp    */
    eb(0x81); eb(0xEC);
    int fp = clen;
    ed(0);                        /* sub esp, frame (patched below) */

    int bt = next_tok();
    if (bt != P_LBRACE) {
        cerror("expected '{' for function body");
        nlv = nlv0; frame_used = 0; return;
    }
    parse_block_inner();          /* consumes the matching '}' */
    if (cc_err) { nlv = nlv0; frame_used = 0; return; }

    patch32(0, fp, frame_used);
    eb(0x31); eb(0xC0);           /* xor eax, eax (fall-through return 0) */
    eb(0x89); eb(0xEC);           /* mov esp, ebp */
    eb(0x5D);                     /* pop ebp       */
    eb(0xC3);                     /* ret           */

    nlv = nlv0;
    frame_used = 0;
}

/* a top-level declaration: variables (globals) or a function */
static void parse_global(int base_es, int stars, int us)
{
    for (;;) {
        int t = next_tok();
        if (t != T_ID) { cerror("expected a name"); return; }
        char nm[CC_NAME_MAX];
        int i = 0;
        while (tok_name[i] && i < CC_NAME_MAX - 1) { nm[i] = tok_name[i]; i++; }
        nm[i] = 0;

        int t2 = next_tok();
        if (t2 == P_LPAREN) {                 /* function definition */
            parse_function(nm, base_es, stars);
            return;
        }
        if (find_gv(nm)) { cerror("duplicate global variable"); return; }
        if (ngv >= CC_MAX_GV) { cerror("too many globals"); return; }
        struct gvar *g = &gv[ngv++];
        ucopy(g->name, nm, CC_NAME_MAX - 1); g->name[CC_NAME_MAX - 1] = 0;
        int es, pes;
        if (stars > 0) { es = 4; pes = (stars == 1 ? base_es : 4); }
        else           { es = base_es; pes = 0; }
        g->es = es; g->pes = pes; g->us = us; g->arr_us = us;
        g->isarr = 0; g->arr_es = 0;

        int arr_bytes = 0;
        if (t2 == P_LBRACK) {
            int t3 = next_tok();
            if (t3 != T_NUM) { cerror("array size must be a constant"); return; }
            int sz = tok_val;
            t3 = next_tok();
            if (t3 != P_RBRACK) { cerror("expected ']'"); return; }
            if (sz <= 0 || sz > 16384) { cerror("bad array size"); return; }
            g->isarr = 1;
            g->arr_es = (stars > 0 ? 4 : base_es);
            arr_bytes = sz * g->arr_es;
        }
        if (dlen + (g->isarr ? arr_bytes : 4) > CC_MAX_DAT) {
            cerror("data segment too large"); return;
        }
        g->off = dlen;
        dlen += (g->isarr ? arr_bytes : 4);

        if (t2 == P_ASSIGN) {
            int ti = next_tok();
            if (ti == T_NUM) {
                if (g->isarr && g->arr_es == 1) dat[g->off] = (char)(unsigned char)tok_val;
                else                             patch32(1, g->off, tok_val);
            } else if (ti == T_STR) {
                if (g->isarr && g->arr_es == 1) {
                    if (tok_slen + 1 > arr_bytes) { cerror("string too long for array"); return; }
                    for (int k = 0; k < tok_slen; k++) dat[g->off + k] = tok_str[k];
                    dat[g->off + tok_slen] = 0;
                } else {
                    int idx = rod_add(tok_str, tok_slen);
                    if (cc_err) return;
                    fix_add(1, g->off, 2, idx, 0);
                }
            } else {
                cerror("global initializer must be a constant or string");
                return;
            }
        }
        /* t2 may already BE the terminator (int g;) or a continuation
         * (int a, b;) - only arrays/initializers leave a ';' to come. */
        if (t2 == P_SEMI) return;
        if (t2 == P_COMMA) continue;
        int t5 = next_tok();
        if (t5 == P_SEMI) return;
        if (t5 == P_COMMA) continue;
        cerror("expected ';' or ',' after declaration");
        return;
    }
}

/* struct definition: struct NAME { type field; ... }; */
static void parse_struct_def(void)
{
    int t = next_tok();
    if (t != T_ID) { cerror("expected struct name"); return; }
    char nm[CC_NAME_MAX];
    int i = 0;
    while (tok_name[i] && i < CC_NAME_MAX - 1) { nm[i] = tok_name[i]; i++; }
    nm[i] = 0;

    if (find_sdef(nm)) { cerror("duplicate struct definition"); return; }
    if (nsdef >= CC_MAX_STRUCT) { cerror("too many struct definitions"); return; }
    struct sdef *sd = &sdefs[nsdef++];
    ucopy(sd->name, nm, CC_NAME_MAX - 1);
    sd->name[CC_NAME_MAX - 1] = 0;
    sd->nfields = 0;
    sd->size = 0;

    t = next_tok();
    if (t != P_LBRACE) { cerror("expected '{' for struct body"); return; }

    for (;;) {
        t = next_tok();
        if (t == P_RBRACE) break;
        if (t == P_EOF) { cerror("unexpected EOF in struct body"); return; }
        unget_tok(t);

        /* parse field type */
        int base_es, stars, fus;
        int ft = next_tok();
        if (ft == K_STRUCT) { cerror("struct fields cannot be structs (yet)"); return; }
        if (!parse_type_from(ft, &base_es, &stars, &fus)) return;
        if (stars > 0) { cerror("struct fields cannot be pointers (yet)"); return; }

        int nt = next_tok();
        if (nt != T_ID) { cerror("expected field name"); return; }
        char fn[CC_NAME_MAX];
        int j = 0;
        while (tok_name[j] && j < CC_NAME_MAX - 1) { fn[j] = tok_name[j]; j++; }
        fn[j] = 0;

        if (sd->nfields >= CC_MAX_FIELDS) { cerror("too many fields"); return; }
        struct sfield *f = &sd->fields[sd->nfields++];
        ucopy(f->name, fn, CC_NAME_MAX - 1);
        f->name[CC_NAME_MAX - 1] = 0;
        f->es = base_es;
        f->pes = 0;
        f->us = fus;
        f->off = sd->size;
        sd->size += base_es;
        sd->size = (sd->size + 3) & ~3;  /* align to 4 bytes */

        /* expect ';' after field */
        int st = next_tok();
        if (st != P_SEMI) { cerror("expected ';' after field"); return; }
    }

    /* expect ';' after '}' */
    t = next_tok();
    if (t != P_SEMI) { cerror("expected ';' after struct definition"); return; }
}

/* whole translation unit */
static void parse_program(void)
{
    for (;;) {
        int t = next_tok();
        if (t == P_EOF) return;
        if (cc_err) return;
        if (t == K_STRUCT) {
            parse_struct_def();
            if (cc_err) return;
        } else if (t == K_INT || t == K_CHAR || t == K_VOID || t == K_UNSIGNED) {
            int base_es, stars, us;
            if (!parse_type_from(t, &base_es, &stars, &us)) return;
            parse_global(base_es, stars, us);
            if (cc_err) return;
        } else {
            cerror("expected a declaration or function at top level");
            return;
        }
    }
}/* ------------------------------------------------------------------ */
/* output: entry stub, fixups, ELF32 writer, driver                    */
/* ------------------------------------------------------------------ */

/* Mirrors user/start.asm: the kernel enters with ESP -> argc, argv at
 * ESP+4. Pull them, call main, exit with its return value. */
static void emit_entry_stub(void)
{
    entry_off = clen;                             /* e_entry must point here, not code[0] */
    eb(0x8B); eb(0x04); eb(0x24);                 /* mov eax, [esp]    */
    eb(0x8D); eb(0x44); eb(0x24); eb(0x04);       /* lea ecx, [esp+4]  */
    eb(0x51);                                     /* push ecx (argv)   */
    eb(0x50);                                     /* push eax (argc)   */
    eb(0xE8);
    int p = clen;
    ed(0);
    fix_add(0, p, 0, 0, "main");
    eb(0x83); eb(0xC4); eb(0x08);                 /* add esp, 8 */
    eb(0x89); eb(0xC3);                           /* mov ebx, eax */
    eb(0xB8); ed(1);                              /* mov eax, SYS_EXIT */
    eb(0xCD); eb(0x81);                           /* int 0x81 */
    eb(0xEB); eb(0xFE);                           /* jmp self */
}

static void resolve_fixups(void)
{
    int rod_off = TEXT_OFF + clen;
    int dat_off = rod_off + rlen;
    for (int i = 0; i < nfx; i++) {
        int val = 0;
        if (fx[i].kind == 0) {                    /* call: rel32 */
            struct func *f = find_fn(fx[i].nm);
            if (!f || f->code_off < 0) {
                cc_err = 1;                       /* name the function */
                out("cc: line ");
                outi(cc_line);
                out(": error: undefined function: ");
                out(fx[i].nm);
                out("\n");
                return;
            }
            /* rel32 is relative to the NEXT instruction (pos + 4), so the
             * displacement is target - (pos + 4). fx[i].pos is the offset of
             * the 4-byte field (right after the E8 opcode), captured after
             * the opcode in emit_call. */
            val = f->code_off - (fx[i].pos + 4);
        } else if (fx[i].kind == 1) {             /* global address */
            struct gvar *g = find_gv(fx[i].nm);
            if (!g) { cerror("undefined variable"); return; }
            val = CC_BASE + dat_off + g->off;
        } else if (fx[i].kind == 2) {             /* string address */
            val = CC_BASE + rod_off + fx[i].idx;
        } else if (fx[i].kind == 3) {             /* libc call: absolute */
            /* find the function address in the libc_funcs table */
            unsigned int addr = 0;
            for (int j = 0; j < N_LIBC_FUNCS; j++) {
                if (ucmp(fx[i].nm, libc_funcs[j].name) == 0) {
                    addr = libc_funcs[j].addr;
                    break;
                }
            }
            if (!addr) { cerror("undefined libc function"); return; }
            /* rel32 is relative to the NEXT instruction (pos + 4) */
            val = addr - (CC_BASE + TEXT_OFF + fx[i].pos + 4);
        }
        patch32(fx[i].sec, fx[i].pos, val);
    }
}

static char elfhdr[TEXT_OFF];  /* 128 bytes: ehdr (52) + 2 phdrs (64) + padding */
static int eh_p;
static void ehb(int v) { elfhdr[eh_p++] = (char)(unsigned char)v; }
static void ehw(int v) { ehb(v); ehb(v >> 8); }
static void ehd(int v) { ehb(v); ehb(v >> 8); ehb(v >> 16); ehb(v >> 24); }

static void build_elfhdr(void)
{
    eh_p = 0;
    ehb(0x7F); ehb('E'); ehb('L'); ehb('F');
    ehb(1);                                       /* ELFCLASS32  */
    ehb(1);                                       /* ELFDATA2LSB */
    ehb(1);                                       /* EV_CURRENT  */
    for (int i = 7; i < 16; i++) ehb(0);
    ehw(2);                                       /* e_type   ET_EXEC */
    ehw(3);                                       /* e_machine EM_386 */
    ehd(1);                                       /* e_version        */
    ehd(CC_BASE + TEXT_OFF + entry_off);          /* e_entry          */
    ehd(52);                                      /* e_phoff          */
    ehd(0);                                       /* e_shoff          */
    ehd(0);                                       /* e_flags          */
    ehw(52);                                      /* e_ehsize         */
    ehw(32);                                      /* e_phentsize      */
    ehw(2);                                       /* e_phnum          */
    ehw(0);                                       /* e_shentsize      */
    ehw(0);                                       /* e_shnum          */
    ehw(0);                                       /* e_shstrndx       */
    int total = TEXT_OFF + clen + rlen + dlen;
    /* PHDR 0: user code (CC_BASE .. CC_BASE+total) */
    ehd(1);                                       /* p_type   PT_LOAD */
    ehd(0);                                       /* p_offset         */
    ehd(CC_BASE);                                 /* p_vaddr          */
    ehd(CC_BASE);                                 /* p_paddr          */
    ehd(total);                                   /* p_filesz         */
    ehd(total);                                   /* p_memsz          */
    ehd(7);                                       /* p_flags  RWX     */
    ehd(0x1000);                                  /* p_align          */
    /* PHDR 1: libc blob (LIBC_BASE .. LIBC_BASE+LIBC_MEMSZ) */
    ehd(1);                                       /* p_type   PT_LOAD */
    ehd(total);                                   /* p_offset         */
    ehd(LIBC_BASE);                               /* p_vaddr          */
    ehd(LIBC_BASE);                               /* p_paddr          */
    ehd(LIBC_FILESZ);                             /* p_filesz         */
    ehd(LIBC_MEMSZ);                              /* p_memsz          */
    ehd(7);                                       /* p_flags  RWX     */
    ehd(1);                                       /* p_align          */
    while (eh_p < TEXT_OFF) ehb(0);               /* pad to TEXT_OFF  */
}

static int write_elf(const char *path)
{
    sys_unlink(path);                 /* replace any existing file */
    int fd = sys_open(path, O_WRONLY | O_CREAT);
    if (fd < 0) { out("cc: cannot create output file\n"); return 1; }
    build_elfhdr();
    if (sys_write(fd, elfhdr, TEXT_OFF) != TEXT_OFF ||
        sys_write(fd, code, clen)   != clen ||
        sys_write(fd, rod, rlen)    != rlen ||
        sys_write(fd, dat, dlen)    != dlen ||
        sys_write(fd, (const char *)libc_blob, LIBC_FILESZ) != LIBC_FILESZ) {
        sys_close(fd);
        out("cc: error writing output\n");
        return 1;
    }
    sys_close(fd);
    sys_chmod(path, 0755);
    return 0;
}

int main(int argc, char **argv)
{
    const char *outpath = 0;
    const char *srcpath = 0;
    for (int i = 1; i < argc; i++) {
        char *a = argv[i];
        if (a[0] == '-' && a[1] == 'o' && a[2] == 0) {
            if (i + 1 >= argc) { out("cc: -o needs an argument\n"); return 1; }
            outpath = argv[++i];
        } else if (a[0] == '-' && a[1] != 0) {
            out("cc: unknown option\n"); return 1;
        } else {
            if (srcpath) { out("cc: only one source file\n"); return 1; }
            srcpath = a;
        }
    }
    if (!srcpath) { out("usage: cc [-o OUTFILE] SOURCE.c\n"); return 1; }

    char defout[256];
    if (!outpath) {
        int n = ulen(srcpath);
        if (n >= 2 && srcpath[n - 2] == '.' && srcpath[n - 1] == 'c' && n - 2 < 255) {
            ucopy(defout, srcpath, n - 2);
            defout[n - 2] = 0;
        } else {
            int m = n < 255 ? n : 255;
            ucopy(defout, srcpath, m);
            defout[m] = 0;
        }
        outpath = defout;
    }

    int fd = sys_open(srcpath, O_RDONLY);
    if (fd < 0) { out("cc: cannot open source\n"); return 1; }
    int n = sys_read(fd, src, CC_MAX_SRC - 1);
    sys_close(fd);
    if (n < 0) { out("cc: cannot read source\n"); return 1; }
    src[n] = 0;

    sp = 0;
    cc_line = 1;
    parse_program();
    if (cc_err) { out("cc: compilation failed\n"); return 1; }

    struct func *m = find_fn("main");
    if (!m || m->code_off < 0) { out("cc: no main() function\n"); return 1; }

    emit_entry_stub();
    resolve_fixups();
    if (cc_err) { out("cc: compilation failed\n"); return 1; }

    return write_elf(outpath);
}