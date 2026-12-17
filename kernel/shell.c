#include "shell.h"
#include "console.h"
#include "fs.h"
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
 * '>' / '>>' redirection tokens. Returns 0 on success. */
static int parse_line(char *line, cmdline_t *cmd)
{
    int sp = 0;
    char *p = line;

    cmd->argc = 0;
    cmd->redir = -1;
    cmd->redir_file = NULL;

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

    /* Extract redirection */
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
    if (b)
        return b->fn(cmd->argc, cmd->argv);

    /* Not a builtin: look for a program in the filesystem */
    int node = fs_resolve(cmd->argv[0], cwd);
    if (node < 0)
        node = path_find(cmd->argv[0]);

    if (node >= 0) {
        if (fs_type(node) == FS_TYPE_DIR) {
            kprintf("sh: %s: is a directory\n", cmd->argv[0]);
            return 126;
        }
        return run_script(node);
    }

    kprintf("sh: %s: command not found\n", cmd->argv[0]);
    return 127;
}

/* ---------- public entry points ---------- */

void shell_exec(const char *line)
{
    cmdline_t cmd;
    char *mutable_line = (char *)line;

    if (parse_line(mutable_line, &cmd) < 0)
        return;
    if (cmd.argc == 0)
        return;

    /* Set up output redirection */
    int target = -1;
    if (cmd.redir_file) {
        char name[FS_MAX_NAME];
        int parent = fs_resolve_parent(cmd.redir_file, cwd, name);

        if (parent < 0 || !name[0]) {
            kprintf("sh: cannot open '%s': No such file or directory\n",
                    cmd.redir_file);
            return;
        }
        if (fs_type(parent) != FS_TYPE_DIR) {
            kprintf("sh: %s: Not a directory\n", cmd.redir_file);
            return;
        }

        int node = fs_find_child(parent, name);
        if (node < 0) {
            node = fs_create_file(parent, name);
            if (node < 0) {
                kprintf("sh: cannot create '%s': filesystem full\n",
                        cmd.redir_file);
                return;
            }
        } else if (fs_type(node) != FS_TYPE_FILE) {
            kprintf("sh: %s: Is a directory\n", cmd.redir_file);
            return;
        }

        if (cmd.redir == 0)
            fs_write_file(node, "", 0, 0);   /* truncate */

        console_set_target(node);
        target = node;
    }

    dispatch(&cmd);

    if (target >= 0)
        console_set_target(-1);
}

void shell_run(void)
{
    char line[MAX_LINE];

    for (;;) {
        make_pwd();
        kprintf("%s> ", pwd_buf);
        console_gets(line, MAX_LINE);
        shell_exec(line);
    }
}