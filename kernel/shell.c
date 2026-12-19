#include "shell.h"
#include "console.h"
#include "fs.h"
#include "keyboard.h"
#include "pipe.h"
#include "proc.h"
#include "sched.h"
#include "string.h"
#include "types.h"

#define MAX_LINE  256
#define MAX_ARGS  16
#define MAX_PATH  160
#define SCRIPT_DEPTH_MAX 4

typedef struct {
    int   argc;
    char *argv[MAX_ARGS];
    int   redir;          /* -1 none, 0 for '>', 1 for '>>' */
    char *redir_file;     /* target path, NULL if none */
    char *input_file;     /* path for '<' redirection, NULL if none */
    int   background;     /* trailing '&' token: run as a background task */
} cmdline_t;

#define ROOT_NODE FS_ROOT_INO

static int cwd = ROOT_NODE;

/* Current script nesting depth (guards against runaway recursion) */
static int script_depth;

/* ---------- parameter and variable expansion ---------- */

/* Exit status of the last command, exposed as $? in scripts and on
 * the prompt. Updated by shell_exec after every command line. */
static int last_status;

/* The running script's context: $0 is the name it was invoked as,
 * $1..$9 its arguments. Saved and restored around run_script so a
 * nested script sees its own arguments, not its caller's. */
static char script_name[64] = "sh";
static char script_args[9][64];
static int  script_nargs;

#define EXPAND_MAX (4 * MAX_LINE)

/* ---------- $((expr)) arithmetic ----------
 * Tiny recursive-descent evaluator: numbers, environment names
 * (0 when unset), + - * / %, unary minus and parentheses. Division
 * or modulo by zero yields 0 (an int divide by zero would trap the
 * CPU). Nesting is capped so a malformed script cannot blow the
 * kernel stack. */
#define ARITH_DEPTH_MAX 16
static int arith_depth;

static int arith_expr(const char **pp);

static int arith_factor(const char **pp)
{
    const char *p = *pp;
    while (*p == ' ')
        p++;

    if (*p == '-') {
        p++;
        int v = arith_factor(&p);
        *pp = p;
        return -v;
    }
    if (*p == '+') {
        p++;
        int v = arith_factor(&p);
        *pp = p;
        return v;
    }
    if (*p == '(') {
        p++;
        if (arith_depth >= ARITH_DEPTH_MAX) {
            *pp = p;
            return 0;
        }
        arith_depth++;
        int v = arith_expr(&p);
        arith_depth--;
        while (*p == ' ')
            p++;
        if (*p == ')')
            p++;
        *pp = p;
        return v;
    }
    if (*p >= '0' && *p <= '9') {
        int v = 0;
        while (*p >= '0' && *p <= '9') {
            v = v * 10 + (*p - '0');
            p++;
        }
        *pp = p;
        return v;
    }

    /* Bare name: the environment value parsed as a decimal (0 if
     * unset or non-numeric). */
    char name[ENV_NAME_MAX];
    int nn = 0;
    while ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
           (*p >= '0' && *p <= '9') || *p == '_') {
        if (nn < ENV_NAME_MAX - 1)
            name[nn++] = *p;
        p++;
    }
    *pp = p;
    if (nn == 0)
        return 0;
    name[nn] = 0;
    char val[ENV_VAL_MAX];
    if (env_get(name, val, (int)sizeof(val)) < 0)
        return 0;
    int v = 0;
    for (const char *q = val; *q >= '0' && *q <= '9'; q++)
        v = v * 10 + (*q - '0');
    return v;
}

static int arith_term(const char **pp)
{
    const char *p = *pp;
    int v = arith_factor(&p);
    for (;;) {
        while (*p == ' ')
            p++;
        if (*p == '*') {
            p++;
            v *= arith_factor(&p);
        } else if (*p == '/') {
            p++;
            int d = arith_factor(&p);
            v = d ? v / d : 0;
        } else if (*p == '%') {
            p++;
            int d = arith_factor(&p);
            v = d ? v % d : 0;
        } else {
            break;
        }
    }
    *pp = p;
    return v;
}

static int arith_expr(const char **pp)
{
    const char *p = *pp;
    int v = arith_term(&p);
    for (;;) {
        while (*p == ' ')
            p++;
        if (*p == '+') {
            p++;
            v += arith_term(&p);
        } else if (*p == '-') {
            p++;
            v -= arith_term(&p);
        } else {
            break;
        }
    }
    *pp = p;
    return v;
}

static void app_str(char *out, int *o, int max, const char *s)
{
    while (*s) {
        if (*o < max - 1)
            out[(*o)++] = *s;
        s++;
    }
}

static void app_num(char *out, int *o, int max, int v)
{
    char tmp[16];
    int i = 0;
    unsigned long uv;
    int neg = v < 0;

    uv = neg ? (unsigned long)(-(long)v) : (unsigned long)v;
    if (!uv)
        tmp[i++] = '0';
    while (uv) {
        tmp[i++] = (char)('0' + (int)(uv % 10));
        uv /= 10;
    }
    if (neg)
        tmp[i++] = '-';
    for (int j = i - 1; j >= 0; j--)
        if (*o < max - 1)
            out[(*o)++] = tmp[j];
}

/* Expand $0..$9, $#, $@, $? and $NAME (environment variable) in a
 * line. Single quotes keep the text literal; double-quoted and
 * unquoted text expands. Expansion is textual and happens before
 * tokenizing: a quoted value stays one argument because the quote
 * characters survive into parse_line, which keeps quoted text
 * together. Unknown variables expand to nothing. */
static void expand_line(const char *in, char *out, int max)
{
    int o = 0;
    int sq = 0;                        /* inside single quotes: literal */
    const char *p = in;

    while (*p) {
        if (*p == '\'') {
            sq = !sq;
            if (o < max - 1)
                out[o++] = *p++;
            continue;
        }
        if (*p != '$' || sq) {
            if (o < max - 1)
                out[o++] = *p++;
            continue;
        }

        p++;                            /* skip the '$' */
        char c = *p;
        if (c == '(' && p[1] == '(') {
            /* $((expr)): arithmetic. arith_expr stops at the first
             * closing paren of the expression; two ')' close it. */
            p += 2;
            int v = arith_expr(&p);
            app_num(out, &o, max, v);
            if (*p == ')')
                p++;
            if (*p == ')')
                p++;
            continue;
        }
        if (c == '?') {
            app_num(out, &o, max, last_status);
            p++;
            continue;
        }
        if (c == '#') {
            app_num(out, &o, max, script_nargs);
            p++;
            continue;
        }
        if (c >= '0' && c <= '9') {
            int n = c - '0';
            p++;
            if (n == 0)
                app_str(out, &o, max, script_name);
            else if (n <= script_nargs)
                app_str(out, &o, max, script_args[n - 1]);
            continue;
        }
        if (c == '@') {
            p++;
            for (int i = 0; i < script_nargs; i++) {
                if (i && o < max - 1)
                    out[o++] = ' ';
                app_str(out, &o, max, script_args[i]);
            }
            continue;
        }
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') {
            /* p points at the first name character (c); collect the
             * whole name starting there. */
            char name[ENV_NAME_MAX];
            int nn = 0;
            while ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
                   (*p >= '0' && *p <= '9') || *p == '_') {
                if (nn < ENV_NAME_MAX - 1)
                    name[nn++] = *p;
                p++;
            }
            name[nn] = 0;
            char val[ENV_VAL_MAX];
            if (env_get(name, val, (int)sizeof(val)) >= 0)
                app_str(out, &o, max, val);
            continue;
        }
        /* A lone '$', or one followed by anything else, stays literal. */
        if (o < max - 1)
            out[o++] = '$';
    }
    out[o < max ? o : max - 1] = 0;
}

/* True when a token looks like NAME=VALUE (a variable assignment). */
static int is_assign(const char *s)
{
    char c = s[0];
    if ((c < 'a' || c > 'z') && (c < 'A' || c > 'Z') && c != '_')
        return 0;
    int i = 1;
    for (; s[i]; i++) {
        c = s[i];
        if ((c < 'a' || c > 'z') && (c < 'A' || c > 'Z') &&
            (c < '0' || c > '9') && c != '_')
            break;
    }
    return s[i] == '=';
}

/* ---------- pwd support ---------- */

static void build_path_rec(int node, char *out)
{
    if (node <= FS_ROOT_INO) {
        strcat(out, "/");
        return;
    }
    build_path_rec(fs_parent(node), out);
    strcat(out, fs_name(node));
    strcat(out, "/");
}

static char pwd_buf[MAX_PATH];

static void make_pwd(void)
{
    pwd_buf[0] = 0;
    build_path_rec(cwd, pwd_buf);
    int len = strlen(pwd_buf);
    if (len > 1 && pwd_buf[len - 1] == '/')
        pwd_buf[len - 1] = 0;
}

int shell_get_cwd(void)
{
    return cwd;
}

void shell_set_cwd(int node)
{
    cwd = node;
}

void shell_print_pwd(void)
{
    make_pwd();
    kprintf("%s\n", pwd_buf);
}

/* ---------- line parsing ---------- */

static char parse_store[4 * MAX_LINE];

/* Tokenize a command line. Supports double and single quotes (single
 * quotes keep the text literal - no '$' expansion inside), splits out
 * '>' / '>>' / '<' redirection tokens and '|' pipe tokens, and applies
 * leading NAME=VALUE tokens as variable assignments (into the
 * kernel-global environment table). Returns 0 on success. */
static int parse_line(char *line, cmdline_t *cmd)
{
    int sp = 0;
    char *p = line;

    cmd->argc = 0;
    cmd->redir = -1;
    cmd->redir_file = NULL;
    cmd->input_file = NULL;
    cmd->background = 0;

    while (*p) {
        while (*p == ' ' || *p == '\t')
            p++;
        if (!*p)
            break;
        if (sp > (int)sizeof(parse_store) - 64)
            break;

        int start = sp;
        int in_quote = 0;
        int in_squote = 0;

        while (*p) {
            if (*p == '"') {
                in_quote = !in_quote;
                p++;
                continue;
            }
            if (*p == '\'') {
                in_squote = !in_squote;
                p++;
                continue;
            }
            if (!in_quote && !in_squote && (*p == ' ' || *p == '\t'))
                break;
            parse_store[sp++] = *p++;
        }
        parse_store[sp++] = 0;

        if (cmd->argc < MAX_ARGS)
            cmd->argv[cmd->argc++] = &parse_store[start];
    }

    /* Extract '<' input redirection */
    for (int i = 0; i < cmd->argc; i++) {
        if (strcmp(cmd->argv[i], "<") == 0) {
            if (i + 1 < cmd->argc) {
                cmd->input_file = cmd->argv[i + 1];
                /* remove both tokens */
                for (int j = i; j + 2 < cmd->argc; j++)
                    cmd->argv[j] = cmd->argv[j + 2];
                cmd->argc -= 2;
            } else {
                kprintf("sh: syntax error near unexpected token `<'\n");
                return -1;
            }
            break;
        }
    }

    /* Extract '>' / '>>' output redirection */
    for (int i = 0; i < cmd->argc; i++) {
        if (strcmp(cmd->argv[i], ">") == 0 ||
            strcmp(cmd->argv[i], ">>") == 0) {
            cmd->redir = (cmd->argv[i][1] == 0) ? 0 : 1;
            if (i + 1 < cmd->argc) {
                cmd->redir_file = cmd->argv[i + 1];
                /* remove both tokens */
                for (int j = i; j + 2 < cmd->argc; j++)
                    cmd->argv[j] = cmd->argv[j + 2];
                cmd->argc -= 2;
            } else {
                kprintf("sh: syntax error near unexpected token `>'\n");
                return -1;
            }
            break;
        }
    }

    /* Extract a trailing '&' background token (anywhere, like the
     * redirection tokens): the command runs as a background task and
     * the shell returns immediately. */
    for (int i = 0; i < cmd->argc; i++) {
        if (strcmp(cmd->argv[i], "&") == 0) {
            cmd->background = 1;
            for (int j = i; j + 1 < cmd->argc; j++)
                cmd->argv[j] = cmd->argv[j + 1];
            cmd->argc -= 1;
            break;
        }
    }

    /* Leading NAME=VALUE tokens are variable assignments. They go into
     * the kernel-global environment table (like exported variables),
     * so programs see them via sys_getenv too. A line of only
     * assignments runs no command (status 0). */
    while (cmd->argc > 0 && is_assign(cmd->argv[0])) {
        char *eq = strchr(cmd->argv[0], '=');
        *eq = 0;
        int rc = env_set(cmd->argv[0], eq + 1);
        if (rc != 0) {
            kprintf("sh: %s: %s\n", cmd->argv[0],
                    rc == -ENFILE ? "environment table full"
                                  : "invalid assignment");
            return -1;
        }
        for (int j = 0; j + 1 < cmd->argc; j++)
            cmd->argv[j] = cmd->argv[j + 1];
        cmd->argc--;
    }

    return 0;
}

/* ---------- script execution ---------- */

#define SCRIPT_LINES_MAX 128

/* Per-depth buffers: a nested script must not clobber its caller's
 * script text or line array. script_bufs[k] / script_lines[k] hold the
 * script running at nesting level k; expand_bufs[k] is shell_exec's
 * working buffer while running at depth k (the interactive shell is
 * depth 0, so its buffer is expand_bufs[0]). */
static char script_bufs[SCRIPT_DEPTH_MAX][4096];
static char *script_lines[SCRIPT_DEPTH_MAX][SCRIPT_LINES_MAX];
static char expand_bufs[SCRIPT_DEPTH_MAX + 1][EXPAND_MAX];

/* ---------- control flow inside scripts ----------
 * if CMD; then ... [else ...] fi
 * while CMD; do ... done
 * for VAR in WORD...; do ... done
 * The keyword may also sit on its own line after the header (then/do
 * on the next line). Blocks nest (up to 32 deep); a script's exit
 * status is its last command's, and each construct's status is its
 * last body command's. elif is not supported - nest an if inside the
 * else branch. */

#define WHILE_MAX 100000
#define BLOCK_DEPTH_MAX 32

/* Skip leading whitespace. */
static char *ln_trim(char *ln)
{
    while (*ln == ' ' || *ln == '\t')
        ln++;
    return ln;
}

/* Does the trimmed line start with keyword kw, ending at a space,
 * tab or end of line? True for the bare keyword and for "kw rest".
 * Manual compare: kernel strncmp stops at *a == 0 and reports a
 * difference, so strncmp("fi","fi",2) != 0 here. */
static int kw_at(char *t, const char *kw)
{
    int kl = (int)strlen(kw);
    for (int i = 0; i < kl; i++)
        if (t[i] != kw[i])
            return 0;
    return t[kl] == 0 || t[kl] == ' ' || t[kl] == '\t';
}

/* Strip a trailing "; kw" or " kw" from s; the trimmed remainder goes
 * to out. 1 on success, 0 when the tail is absent or the remainder is
 * empty. s is not modified. */
static int strip_tail(char *s, char *out, int outmax, const char *kw)
{
    int l = (int)strlen(s);
    while (l > 0 && (s[l - 1] == ' ' || s[l - 1] == '\t'))
        l--;
    int kl = (int)strlen(kw);
    if (l > kl + 1 && s[l - kl - 1] == ' ') {
        if (l > kl + 2 && s[l - kl - 2] == ';')
            l -= kl + 2;          /* "...; kw" */
        else
            l -= kl + 1;          /* "... kw" */
    } else {
        return 0;
    }
    while (l > 0 && (s[l - 1] == ' ' || s[l - 1] == '\t'))
        l--;
    if (l == 0)
        return 0;
    if (l >= outmax)
        l = outmax - 1;
    memcpy(out, s, l);
    out[l] = 0;
    return 1;
}

/* A block header's remainder: the text after the keyword with a
 * trailing "; kw"/" kw" stripped - or the whole trimmed remainder when
 * the next line is exactly kw. 1 on success. */
static int header_rest(char *rest, int next_is_kw, char *out, int outmax,
                       const char *kw)
{
    if (strip_tail(rest, out, outmax, kw))
        return 1;
    if (!next_is_kw)
        return 0;
    char *s = rest;
    while (*s == ' ' || *s == '\t')
        s++;
    int l = (int)strlen(s);
    while (l > 0 && (s[l - 1] == ' ' || s[l - 1] == '\t'))
        l--;
    if (l == 0)
        return 0;
    if (l >= outmax)
        l = outmax - 1;
    memcpy(out, s, l);
    out[l] = 0;
    return 1;
}

/* Is s exactly "kw", with optional trailing whitespace? Used for the
 * else/then/do/else-branch lines, where trailing text is a syntax
 * error, not part of the keyword. */
static int kw_only(char *s, const char *kw)
{
    /* Manual prefix compare: kernel strncmp stops at *a == 0 and then
     * reports a difference, so strncmp("fi","fi",2) != 0 here. */
    int kl = (int)strlen(kw);
    for (int i = 0; i < kl; i++) {
        if (s[i] != kw[i])
            return 0;
    }
    for (int i = kl; ; i++) {
        char c = s[i];
        if (c == 0)
            return 1;
        if (c != ' ' && c != '\t')
            return 0;
    }
}

/* Find the line closing the block opened at lines[i] ("fi" for if,
 * "done" for while/for). Nested blocks count; -1 when unbalanced. */
static int find_block_end(char **lines, int to, int i, const char *closer)
{
    int depth = 1;
    for (int j = i + 1; j < to; j++) {
        char *t = ln_trim(lines[j]);
        if (kw_at(t, "if") || kw_at(t, "while") || kw_at(t, "for"))
            depth++;
        else if (kw_only(t, "fi") || kw_only(t, "done")) {
            if (--depth == 0)
                return kw_only(t, closer) ? j : -1;
        }
    }
    return -1;
}

/* Execute script lines [from, to). Plain lines go through shell_exec;
 * blank lines and '#' comments are skipped. Constructs nest. Returns
 * the exit status of the last command run - that becomes $? for the
 * caller of this script (like a real shell's script exit status). */
static int run_lines_depth;

static int run_lines(char **lines, int from, int to)
{
    int status = 0;

    if (run_lines_depth >= BLOCK_DEPTH_MAX) {
        kprintf("sh: script blocks nested too deep\n");
        return 2;
    }
    run_lines_depth++;

    for (int i = from; i < to; i++) {
        char *t = ln_trim(lines[i]);
        if (!*t || t[0] == '#')
            continue;

        /* if CMD; then ... [else ...] fi */
        if (kw_at(t, "if")) {
            int fi = find_block_end(lines, to, i, "fi");
            if (fi < 0) {
                kprintf("sh: if: missing fi\n");
                status = 2;
                break;
            }
            /* our else: the first 'else' at this block's level */
            int els = -1;
            int depth = 1;
            for (int j = i + 1; j < fi; j++) {
                char *c = ln_trim(lines[j]);
                if (kw_at(c, "if") || kw_at(c, "while") || kw_at(c, "for"))
                    depth++;
                else if (kw_only(c, "fi") || kw_only(c, "done"))
                    depth--;
                else if (depth == 1 && kw_only(c, "else")) {
                    els = j;
                    break;
                }
            }
            char cond[MAX_LINE];
            int has_then = (i + 1 < to) &&
                           kw_only(ln_trim(lines[i + 1]), "then");
            if (!header_rest(t + 2, has_then, cond,
                             (int)sizeof(cond), "then")) {
                kprintf("sh: if: expected '; then'\n");
                status = 2;
                i = fi;
                continue;
            }
            shell_exec(cond);
            if (last_status == 0)
                status = run_lines(lines, i + 1, els >= 0 ? els : fi);
            else if (els >= 0)
                status = run_lines(lines, els + 1, fi);
            else
                status = last_status;
            i = fi;
            continue;
        }

        /* while CMD; do ... done */
        if (kw_at(t, "while")) {
            int done = find_block_end(lines, to, i, "done");
            if (done < 0) {
                kprintf("sh: while: missing done\n");
                status = 2;
                break;
            }
            char cond[MAX_LINE];
            int has_do = (i + 1 < to) &&
                         kw_only(ln_trim(lines[i + 1]), "do");
            if (!header_rest(t + 5, has_do, cond,
                             (int)sizeof(cond), "do")) {
                kprintf("sh: while: expected '; do'\n");
                status = 2;
                i = done;
                continue;
            }
            int guard = 0;
            int ran = 0;
            for (;;) {
                shell_exec(cond);
                if (last_status != 0)
                    break;
                if (++guard > WHILE_MAX) {
                    kprintf("sh: while: more than %d iterations\n",
                            WHILE_MAX);
                    status = 2;
                    break;
                }
                status = run_lines(lines, i + 1, done);
                ran = 1;
            }
            if (!ran)
                status = last_status;
            i = done;
            continue;
        }

        /* for VAR in WORD...; do ... done */
        if (kw_at(t, "for")) {
            int done = find_block_end(lines, to, i, "done");
            if (done < 0) {
                kprintf("sh: for: missing done\n");
                status = 2;
                break;
            }
            char rest[MAX_LINE];
            int has_do = (i + 1 < to) &&
                         kw_only(ln_trim(lines[i + 1]), "do");
            if (!header_rest(t + 3, has_do, rest,
                             (int)sizeof(rest), "do")) {
                kprintf("sh: for: expected 'for VAR in WORDS; do'\n");
                status = 2;
                i = done;
                continue;
            }
            /* rest: "VAR in WORD..." */
            char var[32];
            char words[16][48];
            int nw = 0;
            char *q = rest;
            while (*q == ' ' || *q == '\t')
                q++;
            int vl = 0;
            while (*q && *q != ' ' && *q != '\t' && vl < 31)
                var[vl++] = *q++;
            var[vl] = 0;
            while (*q == ' ' || *q == '\t')
                q++;
            if (!kw_at(q, "in")) {
                kprintf("sh: for: expected 'for VAR in WORDS'\n");
                status = 2;
                i = done;
                continue;
            }
            q += 2;
            while (*q) {
                while (*q == ' ' || *q == '\t')
                    q++;
                if (!*q)
                    break;
                if (nw >= 16) {
                    kprintf("sh: for: too many words (max 16)\n");
                    break;
                }
                int wl = 0;
                while (*q && *q != ' ' && *q != '\t' && wl < 47)
                    words[nw][wl++] = *q++;
                words[nw][wl] = 0;
                nw++;
            }
            int ran = 0;
            for (int w = 0; w < nw; w++) {
                if (env_set(var, words[w]) != 0) {
                    kprintf("sh: for: cannot set %s\n", var);
                    status = 2;
                    break;
                }
                status = run_lines(lines, i + 1, done);
                ran = 1;
            }
            if (!ran)
                status = 0;
            i = done;
            continue;
        }

        /* stray block keywords */
        if (kw_at(t, "fi") || kw_at(t, "done") || kw_at(t, "else") ||
            kw_at(t, "then") || kw_at(t, "do")) {
            kprintf("sh: syntax error: unexpected `%s'\n", t);
            status = 2;
            continue;
        }

        shell_exec(t);
        status = last_status;
    }

    run_lines_depth--;
    return status;
}

static int run_script(int node, const char *name, char **argv, int argc)
{
    if (script_depth >= SCRIPT_DEPTH_MAX) {
        kprintf("sh: script nesting too deep\n");
        return 1;
    }

    /* Save the caller's script context; restore it on the way out so
     * a nested script's $1.. do not leak into its caller. */
    char saved_name[64];
    char saved_args[9][64];
    int  saved_nargs = script_nargs;
    strcpy(saved_name, script_name);
    for (int i = 0; i < saved_nargs; i++)
        strcpy(saved_args[i], script_args[i]);

    /* $0 = the name the script was invoked as, $1.. = its arguments. */
    strncpy(script_name, name, 63);
    script_name[63] = 0;
    script_nargs = argc < 9 ? argc : 9;
    for (int i = 0; i < script_nargs; i++) {
        strncpy(script_args[i], argv[i], 63);
        script_args[i][63] = 0;
    }

    int lvl = script_depth;
    int n = fs_read_file(node, script_bufs[lvl],
                         (int)sizeof(script_bufs[0]) - 1);
    if (n < 0) {
        kprintf("sh: %s: cannot read\n", fs_name(node));
        strcpy(script_name, saved_name);
        script_nargs = saved_nargs;
        for (int i = 0; i < saved_nargs; i++)
            strcpy(script_args[i], saved_args[i]);
        return 1;
    }
    script_bufs[lvl][n] = 0;

    /* Split into lines, skipping a shebang line (#!...) */
    char **lines = script_lines[lvl];
    int nlines = 0;
    char *p = script_bufs[lvl];

    if (p[0] == '#' && p[1] == '!') {
        while (*p && *p != '\n')
            p++;
        if (*p)
            p++;
    }

    while (*p) {
        char *nl = strchr(p, '\n');
        int linelen = nl ? (int)(nl - p) : (int)strlen(p);

        if (nl)
            *nl = 0;
        if (linelen > 0 && p[linelen - 1] == '\r')
            p[linelen - 1] = 0;

        if (nlines < SCRIPT_LINES_MAX) {
            lines[nlines++] = p;
        } else {
            kprintf("sh: script too long (max %d lines)\n", SCRIPT_LINES_MAX);
            break;
        }

        if (!nl)
            break;
        p = nl + 1;
    }

    script_depth++;
    int status = run_lines(lines, 0, nlines);
    script_depth--;

    strcpy(script_name, saved_name);
    script_nargs = saved_nargs;
    for (int i = 0; i < saved_nargs; i++)
        strcpy(script_args[i], saved_args[i]);

    return status;
}

/* Look for a program by bare name: try /bin then /scripts (a poor man's PATH) */
static int path_find(const char *name)
{
    char path[MAX_PATH];

    strcpy(path, "/bin/");
    strcat(path, name);
    int node = fs_resolve(path, ROOT_NODE);
    if (node >= 0)
        return node;

    strcpy(path, "/scripts/");
    strcat(path, name);
    return fs_resolve(path, ROOT_NODE);
}

/* ---------- command dispatch ---------- */

static const cmd_t *find_builtin(const char *name)
{
    for (int i = 0; i < builtin_cmds_count; i++) {
        if (strcmp(builtin_cmds[i].name, name) == 0)
            return &builtin_cmds[i];
    }
    return NULL;
}

static int dispatch(cmdline_t *cmd)
{
    const cmd_t *b = find_builtin(cmd->argv[0]);
    if (b) {
        if (cmd->background) {
            kprintf("sh: built-ins cannot run in background\n");
            return 127;
        }
        return b->fn(cmd->argc, cmd->argv);
    }

    /* Not a builtin: look for a program in the filesystem */
    int node = fs_resolve(cmd->argv[0], cwd);
    if (node < 0)
        node = path_find(cmd->argv[0]);

    if (node >= 0) {
        if (fs_type(node) == FS_TYPE_DIR) {
            kprintf("sh: %s: is a directory\n", cmd->argv[0]);
            return 126;
        }
        /* running a program (ELF or script) needs its execute bit */
        if (!fs_access(node, FS_PERM_X)) {
            kprintf("sh: %s: Permission denied\n", cmd->argv[0]);
            return 126;
        }

        /* ELF executables run as tasks (ring 3, own address space,
         * int 0x81 syscalls); text files run as shell scripts.
         * Only the first 64 bytes are needed to recognise the ELF
         * magic; the loader itself streams headers and segments
         * from the filesystem into the task's memory slot. */
        char magic[64];
        int n = fs_read_file(node, magic, (int)sizeof(magic));
        if (n > 0 && proc_is_elf(magic, n)) {
            /* Sync the syscall cwd with the shell's */
            proc_set_cwd(cwd);

            const char *slash = strrchr(cmd->argv[0], '/');
            const char *tname = slash ? slash + 1 : cmd->argv[0];
            int pid = task_spawn(tname, node, cmd->argc, cmd->argv);
            if (pid < 0) {
                kprintf("sh: %s: cannot start program\n", cmd->argv[0]);
                return 126;
            }

            if (cmd->background)
                return 0;               /* spawn and move on */
            /* Foreground: block until the task exits. The timer drives
             * everything - the tick preempts the shell and runs the task;
             * redirection stays active because sched_wait is still inside
             * dispatch (exec_segment resets the target afterwards). */
            return sched_wait(pid);
        }

        if (cmd->background) {
            kprintf("sh: scripts cannot run in background\n");
            return 127;
        }
        /* The script sees $0 = its invoked name and $1.. = the extra
         * arguments; its exit status is its last command's. */
        return run_script(node, cmd->argv[0], cmd->argv + 1, cmd->argc - 1);
    }

    kprintf("sh: %s: command not found\n", cmd->argv[0]);
    return 127;
}

/* ---------- public entry points ---------- */

/* Execute a single command segment (no pipes). Handles < and > redirection. */
static int exec_segment(cmdline_t *cmd)
{
    if (cmd->argc == 0)
        return 0;

    /* Set up input redirection (< file) */
    int input_target = -1;
    if (cmd->input_file) {
        int node = fs_resolve(cmd->input_file, cwd);
        if (node < 0) {
            kprintf("sh: cannot open '%s': No such file or directory\n",
                    cmd->input_file);
            return 1;
        }
        if (fs_type(node) != FS_TYPE_FILE) {
            kprintf("sh: %s: Is a directory\n", cmd->input_file);
            return 1;
        }
        if (!fs_access(node, FS_PERM_R)) {
            kprintf("sh: %s: Permission denied\n", cmd->input_file);
            return 1;
        }
        console_input_set(node);
        input_target = node;
    }

    /* Set up output redirection (> or >> file) */
    int output_target = -1;
    if (cmd->redir_file) {
        char name[FS_MAX_NAME];
        int parent = fs_resolve_parent(cmd->redir_file, cwd, name);

        if (parent < 0 || !name[0]) {
            kprintf("sh: cannot open '%s': No such file or directory\n",
                    cmd->redir_file);
            console_input_reset();
            return 1;
        }
        if (fs_type(parent) != FS_TYPE_DIR) {
            kprintf("sh: %s: Not a directory\n", cmd->redir_file);
            console_input_reset();
            return 1;
        }

        int node = fs_find_child(parent, name);
        if (node < 0) {
            /* creating the target needs W|X on the parent directory */
            if (!fs_access(parent, FS_PERM_W | FS_PERM_X)) {
                kprintf("sh: %s: Permission denied\n", cmd->redir_file);
                console_input_reset();
                return 1;
            }
            node = fs_create_file(parent, name);
            if (node < 0) {
                kprintf("sh: cannot create '%s': filesystem full\n",
                        cmd->redir_file);
                console_input_reset();
                return 1;
            }
        } else if (fs_type(node) != FS_TYPE_FILE) {
            kprintf("sh: %s: Is a directory\n", cmd->redir_file);
            console_input_reset();
            return 1;
        } else if (!fs_access(node, FS_PERM_W)) {
            /* overwriting/appending needs W on the existing file */
            kprintf("sh: %s: Permission denied\n", cmd->redir_file);
            console_input_reset();
            return 1;
        }

        if (cmd->redir == 0)
            fs_write_file(node, "", 0, 0);   /* truncate */

        console_set_target(node);
        output_target = node;
    }

    int rc = dispatch(cmd);

    if (output_target >= 0)
        console_set_target(-1);
    if (input_target >= 0)
        console_input_reset();

    return rc;
}

void shell_exec(const char *line)
{
    /* Expand $0..$9, $#, $@, $? and $NAME first. The buffer is
     * per-depth so a nested script cannot clobber the caller's
     * expanded line (pipe segments point into it). */
    char *buf = expand_bufs[script_depth];
    expand_line(line, buf, (int)sizeof(expand_bufs[0]));

    /* Check for pipes: split on '|' (not inside quotes) and execute each segment */
    int in_quote = 0;
    char *pipe_positions[MAX_ARGS];
    int pipe_count = 0;

    for (char *p = buf; *p; p++) {
        if (*p == '"' || *p == '\'') {
            in_quote = !in_quote;
            continue;
        }
        if (!in_quote && *p == '|') {
            *p = 0;  /* terminate this segment */
            pipe_positions[pipe_count++] = p + 1;
            if (pipe_count >= MAX_ARGS)
                break;
        }
    }

    if (pipe_count == 0) {
        /* No pipes: execute normally */
        cmdline_t cmd;
        if (parse_line(buf, &cmd) < 0)
            return;
        last_status = exec_segment(&cmd);
        return;
    }

    /* Pipes: allocate one in-kernel FIFO per '|' and run the stages, wiring
     * each producer's stdout to the next consumer's stdin. No temp files. */
    char *segments[MAX_ARGS + 1];
    segments[0] = buf;
    for (int i = 0; i < pipe_count; i++)
        segments[i + 1] = pipe_positions[i];

    int pidx[MAX_ARGS];
    int pipes_ok = 1;
    for (int i = 0; i < pipe_count; i++) {
        pidx[i] = pipe_create();
        if (pidx[i] < 0) {
            pipes_ok = 0;
            break;
        }
    }

    if (!pipes_ok) {
        /* Out of pipe slots: run just the first segment. */
        for (int i = 0; i < pipe_count; i++)
            if (pidx[i] >= 0)
                pipe_reset(pidx[i]);
        cmdline_t cmd;
        if (parse_line(buf, &cmd) >= 0 && cmd.argc > 0)
            last_status = exec_segment(&cmd);
        return;
    }

    for (int i = 0; i <= pipe_count; i++) {
        cmdline_t cmd;
        if (parse_line(segments[i], &cmd) < 0 || cmd.argc == 0)
            continue;
        console_set_in_pipe(i > 0 ? pidx[i - 1] : -1);   /* stdin <- prev pipe */
        console_set_out_pipe(i < pipe_count ? pidx[i] : -1); /* stdout -> next */
        last_status = exec_segment(&cmd);
    }

    console_set_out_pipe(-1);
    console_set_in_pipe(-1);
    for (int i = 0; i < pipe_count; i++)
        pipe_reset(pidx[i]);
}

/* Command history: store the last 32 commands. */
#define HISTORY_SIZE 32
static char history[HISTORY_SIZE][MAX_LINE];
static int history_count;

/* History browsing hook: called by console_gets_hooked when arrow keys are pressed.
 * Up arrow: go to previous history entry. Down arrow: go to next (or clear if past end). */
static int hist_idx = -1;  /* current position (-1 = not browsing) */
static char saved_line[MAX_LINE];  /* save current line when starting to browse */

static int history_hook(int key, char *buf, int *len)
{
    if (key == KEY_UP) {
        if (history_count == 0)
            return 1;  /* nothing to browse */

        if (hist_idx == -1) {
            /* Start browsing: save current line */
            strcpy(saved_line, buf);
            hist_idx = history_count - 1;  /* start from most recent */
        } else if (hist_idx > 0) {
            hist_idx--;
        }

        strcpy(buf, history[hist_idx]);
        *len = strlen(buf);
        return 1;
    }

    if (key == KEY_DOWN) {
        if (hist_idx == -1)
            return 1;  /* not browsing */

        if (hist_idx < history_count - 1) {
            hist_idx++;
            strcpy(buf, history[hist_idx]);
            *len = strlen(buf);
        } else {
            /* Past the end: restore saved line and stop browsing */
            strcpy(buf, saved_line);
            *len = strlen(buf);
            hist_idx = -1;
        }
        return 1;
    }

    return 0;  /* not handled */
}

/* Tab completion: complete the last token on the current line.
 * Completes against: builtin commands, programs in /bin and /scripts,
 * and entries in the current directory.
 * A unique match is inserted; multiple matches are listed; no match
 * does nothing. */
#define COMPLETE_MAX 64

static int complete_hook(int key, char *buf, int *len)
{
    if (key != '\t')
        return 0;

    /* Find the start of the last token (scan backwards from end) */
    int start = *len;
    while (start > 0 && buf[start - 1] != ' ')
        start--;
    if (start >= *len)
        return 1;  /* nothing to complete yet */

    const char *prefix = &buf[start];
    int plen = *len - start;

    /* Candidate names: fs_name() returns a single static buffer, so
     * directory entries must be copied into owned storage. */
    static char cands[COMPLETE_MAX][FS_MAX_NAME];
    int ncands = 0;

    /* Built-in commands */
    for (int i = 0; i < builtin_cmds_count && ncands < COMPLETE_MAX; i++)
        strcpy(cands[ncands++], builtin_cmds[i].name);

    /* Standalone programs in /bin (the shell resolves bare names there) */
    int bin = fs_resolve("/bin", FS_ROOT_INO);
    if (bin > 0 && fs_type(bin) == FS_TYPE_DIR) {
        int nbin = fs_count_children(bin);
        for (int i = 0; i < nbin && ncands < COMPLETE_MAX; i++) {
            int child = fs_child(bin, i);
            if (child >= 0)
                strcpy(cands[ncands++], fs_name(child));
        }
    }

    /* Entries in the current directory */
    int nchildren = fs_count_children(cwd);
    for (int i = 0; i < nchildren && ncands < COMPLETE_MAX; i++) {
        int child = fs_child(cwd, i);
        if (child >= 0)
            strcpy(cands[ncands++], fs_name(child));
    }

    /* Find matches */
    int match_idx[COMPLETE_MAX];
    int nmatches = 0;
    for (int i = 0; i < ncands; i++) {
        if (strncmp(cands[i], prefix, plen) == 0)
            match_idx[nmatches++] = i;
    }

    if (nmatches == 0)
        return 1;  /* no match, do nothing */

    /* Find the common prefix length past the typed prefix */
    const char *first = cands[match_idx[0]];
    int cp = plen;
    for (int i = 1; i < nmatches; i++) {
        const char *c = cands[match_idx[i]];
        if (strlen(c) <= cp || c[cp] != first[cp])
            break;
        cp++;
    }

    if (cp > plen && strlen(first) > cp) {
        /* Common completion: extend buf to the common prefix */
        int newlen = start + cp;
        if (newlen < MAX_LINE) {
            for (int i = plen; i < cp; i++)
                buf[start + i] = first[i];
            *len = newlen;
        }
        return 1;
    }

    if (nmatches == 1 && strlen(first) > plen) {
        /* Single match: insert the rest */
        int complen = strlen(first);
        if (start + complen < MAX_LINE) {
            strcpy(&buf[start], first);
            *len = start + complen;
        }
        return 1;
    }

    /* Multiple matches: list them, then redraw prompt + line */
    kprintf("\n");
    for (int i = 0; i < nmatches; i++)
        kprintf("%s  ", cands[match_idx[i]]);
    kprintf("\n");
    make_pwd();
    kprintf("%s> ", pwd_buf);
    console_puts(buf);
    return 1;
}

/* Combined hook: Tab completion, then history (arrow keys). */
static int line_hook(int key, char *buf, int *len)
{
    if (complete_hook(key, buf, len))
        return 1;
    return history_hook(key, buf, len);
}

/* Public wrapper for the headless self-test: complete the last token
 * of the line in place. */
int shell_complete_line(char *buf, int *len)
{
    return complete_hook('\t', buf, len);
}

void shell_run(void)
{
    char line[MAX_LINE];

    for (;;) {
        make_pwd();
        kprintf("%s> ", pwd_buf);

        /* Reset history browsing state for each new prompt */
        hist_idx = -1;

        int len = console_gets_hooked(line, MAX_LINE, line_hook);

        /* End of input (EOF): stop the prompt loop instead of reprinting
         * the prompt forever. Without this, a headless run (forced EOF)
         * scrolls "> " endlessly and the serial log bloats past 1 MB. */
        if (len < 0)
            break;

        /* Add to history (skip empty and duplicate of last) */
        if (len > 0) {
            if (history_count == 0 || strcmp(line, history[history_count - 1]) != 0) {
                if (history_count < HISTORY_SIZE) {
                    strcpy(history[history_count++], line);
                } else {
                    /* Shift up */
                    for (int i = 0; i < HISTORY_SIZE - 1; i++)
                        strcpy(history[i], history[i + 1]);
                    strcpy(history[HISTORY_SIZE - 1], line);
                }
            }

            /* Only execute non-empty lines */
            shell_exec(line);
        }
    }
}