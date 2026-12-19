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

/* Tokenize a command line. Supports double quotes and splits out
 * '>' / '>>' / '<' redirection tokens and '|' pipe tokens.
 * Returns 0 on success. */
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

        while (*p) {
            if (*p == '"') {
                in_quote = !in_quote;
                p++;
                continue;
            }
            if (!in_quote && (*p == ' ' || *p == '\t'))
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

    return 0;
}

/* ---------- script execution ---------- */

static char script_buf[4096];

static int run_script(int node)
{
    if (script_depth >= SCRIPT_DEPTH_MAX) {
        kprintf("sh: script nesting too deep\n");
        return 1;
    }

    int n = fs_read_file(node, script_buf, (int)sizeof(script_buf) - 1);
    if (n < 0) {
        kprintf("sh: %s: cannot read\n", fs_name(node));
        return 1;
    }
    script_buf[n] = 0;

    script_depth++;

    char *p = script_buf;

    /* Skip a shebang line (#!...) */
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

        if (linelen > 0 && p[0] != '#')
            shell_exec(p);

        if (!nl)
            break;
        p = nl + 1;
    }

    script_depth--;
    return 0;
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
        return run_script(node);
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
    /* Check for pipes: split on '|' (not inside quotes) and execute each segment */
    char buf[MAX_LINE];
    strcpy(buf, line);

    /* Find all pipe positions (outside quotes) */
    int in_quote = 0;
    char *pipe_positions[MAX_ARGS];
    int pipe_count = 0;

    for (char *p = buf; *p; p++) {
        if (*p == '"') {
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
        exec_segment(&cmd);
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
            exec_segment(&cmd);
        return;
    }

    for (int i = 0; i <= pipe_count; i++) {
        cmdline_t cmd;
        if (parse_line(segments[i], &cmd) < 0 || cmd.argc == 0)
            continue;
        console_set_in_pipe(i > 0 ? pidx[i - 1] : -1);   /* stdin <- prev pipe */
        console_set_out_pipe(i < pipe_count ? pidx[i] : -1); /* stdout -> next */
        exec_segment(&cmd);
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