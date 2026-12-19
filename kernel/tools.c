/* Shell built-ins for the Qwnix shell.
 *
 * The plain file tools (ls, cat, echo, wc, grep, head, tail, mkdir, rmdir,
 * touch, rm, cp, mv, uname, date, df) have moved out to standalone ELF32
 * programs in /bin, seeded into the filesystem by fs_format() via
 * kernel/userspace.c. What stays here are commands that need kernel or
 * shell state: navigation (cd/pwd), the editor, filesystem reformatting,
 * the multiuser identity commands, and machine control. */

#include "shell.h"
#include "console.h"
#include "disk.h"
#include "fs.h"
#include "io.h"
#include "string.h"
#include "types.h"
#include "auth.h"
#include "sched.h"
#include "proc.h"

/* The full-screen editor, defined in editor.c */
int cmd_edit(int argc, char **argv);

/* One-line descriptions for the /bin programs, shown by help. Programs
 * a user adds to /bin have no entry and print without a description.
 * Keep alphabetical (help sorts the directory listing anyway). */
static const struct { const char *name; const char *desc; } bin_desc[] = {
    { "cat",      "print file contents" },
    { "cc",       "compile C source to an ELF32 program" },
    { "chown",    "change owner/group (root only)" },
    { "chmod",    "change permission bits (root or owner)" },
    { "cmp",      "compare two files byte by byte" },
    { "cp",       "copy files" },
    { "date",     "print date/time from the RTC clock" },
    { "df",       "report filesystem space used" },
    { "echo",     "print text" },
    { "envtest",  "environment diagnostic (selftest)" },
    { "exectest", "exec diagnostic (selftest)" },
    { "find",     "recursively list a directory" },
    { "forktest", "fork/wait diagnostic (selftest)" },
    { "grep",     "print lines matching a pattern" },
    { "head",     "print the first lines of a file" },
    { "hello",    "print a greeting (ring-3 smoke test)" },
    { "libctest", "C library runtime self-test" },
    { "ls",       "list directory (-l for long format)" },
    { "mkdir",    "create directories" },
    { "mv",       "move / rename" },
    { "probe",    "syscall diagnostic (selftest)" },
    { "rev",      "reverse each line character by character" },
    { "rm",       "remove files" },
    { "rmdir",    "remove empty directories" },
    { "seq",      "print a number sequence" },
    { "sort",     "sort lines" },
    { "tail",     "print the last lines of a file" },
    { "tee",      "copy stdin to stdout and to each file" },
    { "touch",    "create empty files" },
    { "tr",       "translate/delete characters" },
    { "uname",    "print system name" },
    { "uniq",     "filter out repeated adjacent lines" },
    { "wc",       "count lines, words, characters" },
};

/* ---------- help ---------- */

int cmd_help(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    kprintf("Qwnix built-in commands:\n");
    for (int i = 0; i < builtin_cmds_count; i++) {
        char padded[16];
        strncpy(padded, builtin_cmds[i].name, 7);
        padded[7] = 0;
        int len = strlen(padded);
        for (; len < 8; len++)
            padded[len] = ' ';
        padded[len] = 0;
        kprintf("  %s  %s\n", padded, builtin_cmds[i].help);
    }

    /* List the standalone programs living in /bin, alphabetically,
     * each with its one-line description. fs_name returns a static
     * buffer, so names are copied out before sorting. */
    int bin = fs_resolve("/bin", FS_ROOT_INO);
    if (bin > 0 && fs_type(bin) == FS_TYPE_DIR) {
        kprintf("\nPrograms in /bin (run by name or /bin/NAME):\n");
        static char names[64][40];
        int count = fs_count_children(bin);
        if (count > 64)
            count = 64;
        for (int i = 0; i < count; i++) {
            strncpy(names[i], fs_name(fs_child(bin, i)), 38);
            names[i][38] = 0;
        }
        for (int i = 1; i < count; i++) {      /* insertion sort */
            char tmp[40];
            strcpy(tmp, names[i]);
            int j = i - 1;
            while (j >= 0 && strcmp(names[j], tmp) > 0) {
                strcpy(names[j + 1], names[j]);
                j--;
            }
            strcpy(names[j + 1], tmp);
        }
        for (int i = 0; i < count; i++) {
            const char *desc = "";
            for (unsigned d = 0; d < sizeof(bin_desc) / sizeof(bin_desc[0]); d++)
                if (strcmp(bin_desc[d].name, names[i]) == 0) {
                    desc = bin_desc[d].desc;
                    break;
                }
            kprintf("  %-10s  %s\n", names[i], desc);
        }
    }

    /* Usage notes for tools that need more than a one-line description. */
    kprintf("\ncc -o OUTFILE SRC.c\n"
            "  compiles SRC.c to a standalone ELF32 program (OUTFILE;\n"
            "  default: SRC with the .c dropped). The result is mode 0755\n"
            "  and runs by name or path. Supported C: int/char, functions\n"
            "  with recursion, arrays, pointers, compound assignment, the\n"
            "  ternary, if/while/for/do-while/break/continue/return, ++/--,\n"
            "  string literals, and the sys_* syscall builtins (sys_write,\n"
            "  sys_open, ...). No structs, typedefs, floats or #include.\n"
            "  Example:  cc -o /tmp/hello /tmp/hello.c\n"
            "            /tmp/hello\n");
    kprintf("\nchmod MODE FILE...\n"
            "  sets the owner/group/other rwx bits of each file (e.g.\n"
            "  chmod 755 prog.sh, chmod 600 secret.txt). Allowed for the\n"
            "  file's owner or root.\n"
            "chown UID:GID FILE...\n"
            "  changes a file's owner and group. Root only.\n");

    kprintf("\nset NAME=VALUE / unset NAME / env\n"
            "  environment variables, shared by every task (like cwd).\n"
            "  Programs read them with sys_getenv(name, buf, len).\n");

    kprintf("\nScripting: in a script, $1..$9 and $# are its arguments,\n"
            "  $0 its name, $? the last exit status, $NAME an environment\n"
            "  variable; NAME=VALUE assigns one (global, like set).\n"
            "  Single quotes keep text literal; double quotes expand.\n"
            "test EXPR / [ EXPR ]: -f -d -e FILE, -z -n STR, A = B,\n"
            "  A != B, A -eq -ne -lt -le -gt -ge B (exit 0 = true, 1 = false).\n"
            "  A script's exit status is its last command's.\n"
            "$((expr)) does arithmetic: + - * / % and ( ).\n"
            "Control flow in scripts:\n"
            "  if CMD; then ... [else ...] fi\n"
            "  while CMD; do ... done\n"
            "  for VAR in WORD...; do ... done\n"
            "  ('; then' / '; do' may be a lone next line; blocks nest).\n");

    kprintf("\nPrograms stored in the filesystem can be run by path,\n"
            "e.g. /scripts/hello.sh  (or by bare name via /bin, /scripts).\n"
            "Redirection: > truncates a file, >> appends.\n"
            "Quotes: \"words with spaces\" stay one argument.\n"
            "Background: append '&' to run a program concurrently\n"
            "(e.g.  cc -o /tmp/slow /tmp/slow.c ; /tmp/slow &).\n"
            "'jobs' lists running tasks; 'wait' blocks until they finish.\n"
            "The filesystem is disk-backed: files survive reboot.\n"
            "Editor keys: arrows move, Enter new line, Ctrl-S save,\n"
            "Ctrl-Q or Esc quit.\n");
    return 0;
}

/* ---------- cd / pwd ---------- */

int cmd_cd(int argc, char **argv)
{
    const char *path = (argc > 1) ? argv[1] : "/";
    int node = fs_resolve(path, shell_get_cwd());

    if (node < 0) {
        kprintf("cd: %s: No such file or directory\n", path);
        return 1;
    }
    if (fs_type(node) != FS_TYPE_DIR) {
        kprintf("cd: %s: Not a directory\n", path);
        return 1;
    }
    if (!fs_access(node, FS_PERM_X)) {
        kprintf("cd: %s: Permission denied\n", path);
        return 1;
    }

    shell_set_cwd(node);
    return 0;
}

int cmd_pwd(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    shell_print_pwd();
    return 0;
}

/* ---------- format ---------- */

int cmd_format(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "-y") == 0) {
        fs_format();
        kprintf("filesystem formatted\n");
        return 0;
    }

    kprintf("format: this ERASES all files on disk. continue? [y/N] ");
    char ans[8];
    console_gets(ans, (int)sizeof(ans));
    if (ans[0] == 'y' || ans[0] == 'Y') {
        fs_format();
        kprintf("filesystem formatted\n");
    } else {
        kprintf("aborted\n");
    }
    return 0;
}

/* ---------- multiuser ---------- */

int cmd_whoami(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    kprintf("%s\n", auth_current_name());
    return 0;
}

int cmd_id(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    kprintf("uid=%d gid=%d %s\n",
            auth_current_uid(), auth_current_gid(), auth_current_name());
    return 0;
}

int cmd_users(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    int n = auth_user_count();
    for (int i = 0; i < n; i++) {
        const auth_user_t *u = auth_user_at(i);
        if (!u)
            break;
        kprintf("%-12s uid=%-5d gid=%-5d home=%s\n",
                u->name, u->uid, u->gid, u->home);
    }
    return 0;
}

/* Read one secret line from the active input source (keyboard or a
 * '<' redirected file) without echoing. Backspace (0x08) edits; '\n'
 * or '\r' ends the line. Returns the length, or -1 on EOF with nothing
 * typed (so the caller can tell "empty password" from "no input"). */
static int read_secret(char *buf, int maxlen)
{
    int len = 0;
    for (;;) {
        int c = console_getchar_raw_pub();
        if (c < 0)
            return (len > 0) ? len : -1;   /* EOF */
        if (c == '\n' || c == '\r')
            break;
        if (c == 0x08) {
            if (len > 0)
                len--;
            continue;
        }
        if (len < maxlen - 1)
            buf[len++] = (char)c;
    }
    buf[len] = 0;
    return len;
}

int cmd_su(int argc, char **argv)
{
    if (argc < 2) {
        kprintf("usage: su NAME\n");
        return 1;
    }
    const auth_user_t *u = auth_lookup_name(argv[1]);
    if (!u) {
        kprintf("su: unknown user '%s'\n", argv[1]);
        return 1;
    }

    /* Every switch - including to root - needs the password. Read it
     * without echo, then verify against the stored hash before
     * switching; a wrong password changes nothing. */
    char pw[AUTH_PASS_MAX];
    kprintf("Password: ");
    int plen = read_secret(pw, (int)sizeof(pw));
    if (plen < 0) {
        kprintf("\nsu: no password given\n");
        return 1;
    }
    kprintf("\n");

    if (!auth_verify(argv[1], pw)) {
        kprintf("su: incorrect password\n");
        return 1;
    }

    if (auth_switch(argv[1]) != 0) {
        kprintf("su: switch failed\n");
        return 1;
    }
    kprintf("switched to %s (uid %d, gid %d)\n", u->name, u->uid, u->gid);

    /* Like real su: land in the new user's home directory. */
    int hnode = fs_resolve(u->home, 0);
    if (hnode > 0 && fs_type(hnode) == FS_TYPE_DIR)
        shell_set_cwd(hnode);
    else
        shell_set_cwd(FS_ROOT_INO);
    return 0;
}

/* ---------- misc ---------- */

int cmd_clear(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    console_clear();
    return 0;
}

int cmd_reboot(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    kprintf("Rebooting...\n");
    outb(0x64, 0xFE);   /* pulse the keyboard controller reset line */
    for (;;)
        khalt();
    return 0;
}

int cmd_exit(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    kprintf("logout\n");
    for (;;)
        khalt();
    return 0;
}

/* ---------- job control ---------- */

int cmd_jobs(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    kprintf("  PID  STATE        NAME\n");
    for (int i = 0; i < MAX_TASKS; i++) {
        task_t *t = sched_task_at(i);
        if (!t || t->state == TS_FREE)
            continue;
        const char *st =
            t->state == TS_RUNNING   ? "running"  :
            t->state == TS_READY     ? "ready"    :
            t->state == TS_PREEMPTED ? "preempted" :
            t->state == TS_ZOMBIE    ? "zombie"   : "?";
        kprintf("%5d  %-12s  %s\n", t->pid, st, t->name);
    }
    return 0;
}

int cmd_wait(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    sched_wait_all();
    return 0;
}

/* ---------- environment variables ---------- */

int cmd_env(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    char buf[512];
    int n = env_list(buf, (int)sizeof(buf));
    if (n > 0)
        console_write(buf, n);
    return 0;
}

int cmd_set(int argc, char **argv)
{
    if (argc < 2)
        return cmd_env(argc, argv);      /* bare `set` lists */

    char *name = argv[1];
    char *eq = strchr(name, '=');
    if (!eq) {
        kprintf("set: expected NAME=VALUE\n");
        return 1;
    }
    *eq = 0;                             /* split in place */

    /* Value: the part after '=' plus any extra args, joined with
     * spaces (quoting still works: set FOO="a b" is one arg). */
    char val[ENV_VAL_MAX];
    int vn = 0;
    int sl = strlen(eq + 1);
    for (int j = 0; j < sl && vn < ENV_VAL_MAX - 1; j++)
        val[vn++] = eq[1 + j];
    for (int i = 2; i < argc; i++) {
        if (vn > 0 && vn < ENV_VAL_MAX - 1)
            val[vn++] = ' ';
        int l = strlen(argv[i]);
        for (int j = 0; j < l && vn < ENV_VAL_MAX - 1; j++)
            val[vn++] = argv[i][j];
    }
    val[vn] = 0;

    int rc = env_set(name, val);
    if (rc == -ENFILE) {
        kprintf("set: table full (max %d variables)\n", ENV_MAX);
        return 1;
    }
    if (rc == -EINVAL) {
        kprintf("set: bad name or value\n");
        return 1;
    }
    return 0;
}

int cmd_unset(int argc, char **argv)
{
    if (argc < 2) {
        kprintf("usage: unset NAME\n");
        return 1;
    }
    int rc = env_unset(argv[1]);
    if (rc == -ENOENT) {
        kprintf("unset: %s: not set\n", argv[1]);
        return 1;
    }
    return 0;
}

/* ---------- test / [ : conditions for scripts ---------- */

/* Parse a decimal integer (optionally negative). 1 on success. */
static int test_parse_num(const char *s, int *out)
{
    int v = 0;
    int neg = 0;
    if (*s == '-') {
        neg = 1;
        s++;
    }
    if (!*s)
        return 0;
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (*s - '0');
        s++;
    }
    if (*s)
        return 0;
    *out = neg ? -v : v;
    return 1;
}

/* test EXPR / [ EXPR ] - exit 0 when true, 1 when false, 2 on error.
 * Forms: STRING (non-empty), -f/-d/-e FILE, -z/-n STRING, A = B,
 * A != B, and the numeric comparisons A -eq/-ne/-lt/-le/-gt/-ge B.
 * The exit status is what scripts test with $? and if/while. */
int cmd_test(int argc, char **argv)
{
    if (argc > 0 && strcmp(argv[0], "[") == 0) {
        if (argc < 2 || strcmp(argv[argc - 1], "]") != 0) {
            kprintf("test: missing ']'\n");
            return 2;
        }
        argc--;                          /* drop the trailing ']' */
    }
    if (argc < 1) {
        kprintf("usage: test EXPR  (or: [ EXPR ])\n");
        return 2;
    }
    argc--;
    argv++;

    if (argc == 1) {
        if (argv[0][0] == '-') {
            kprintf("test: missing argument\n");
            return 2;
        }
        return argv[0][0] ? 0 : 1;       /* non-empty string */
    }

    if (argc == 2) {
        const char *op = argv[0];
        const char *arg = argv[1];
        if (strcmp(op, "-f") == 0 || strcmp(op, "-d") == 0 ||
            strcmp(op, "-e") == 0) {
            int node = fs_resolve(arg, shell_get_cwd());
            if (node < 0)
                return 1;
            if (strcmp(op, "-f") == 0)
                return fs_type(node) == FS_TYPE_FILE ? 0 : 1;
            if (strcmp(op, "-d") == 0)
                return fs_type(node) == FS_TYPE_DIR ? 0 : 1;
            return 0;                    /* -e: exists */
        }
        if (strcmp(op, "-z") == 0)
            return arg[0] ? 1 : 0;
        if (strcmp(op, "-n") == 0)
            return arg[0] ? 0 : 1;
        kprintf("test: unknown operator '%s'\n", op);
        return 2;
    }

    if (argc == 3) {
        const char *a = argv[0];
        const char *op = argv[1];
        const char *b = argv[2];
        if (strcmp(op, "=") == 0)
            return strcmp(a, b) == 0 ? 0 : 1;
        if (strcmp(op, "!=") == 0)
            return strcmp(a, b) != 0 ? 0 : 1;
        if (strcmp(op, "-eq") == 0 || strcmp(op, "-ne") == 0 ||
            strcmp(op, "-lt") == 0 || strcmp(op, "-le") == 0 ||
            strcmp(op, "-gt") == 0 || strcmp(op, "-ge") == 0) {
            int x, y;
            if (!test_parse_num(a, &x) || !test_parse_num(b, &y)) {
                kprintf("test: expected integers\n");
                return 2;
            }
            if (strcmp(op, "-eq") == 0) return x == y ? 0 : 1;
            if (strcmp(op, "-ne") == 0) return x != y ? 0 : 1;
            if (strcmp(op, "-lt") == 0) return x <  y ? 0 : 1;
            if (strcmp(op, "-le") == 0) return x <= y ? 0 : 1;
            if (strcmp(op, "-gt") == 0) return x >  y ? 0 : 1;
            return x >= y ? 0 : 1;       /* -ge */
        }
        kprintf("test: unknown operator '%s'\n", op);
        return 2;
    }

    kprintf("usage: test EXPR  (or: [ EXPR ])\n");
    return 2;
}

/* ---------- command table ---------- */

const cmd_t builtin_cmds[] = {
    { "help",   cmd_help,   "show this help" },
    { "cd",     cmd_cd,     "change directory" },
    { "pwd",    cmd_pwd,    "print working directory" },
    { "edit",   cmd_edit,   "full-screen text editor" },
    { "format", cmd_format, "rebuild the filesystem (ERASES everything)" },
    { "whoami", cmd_whoami, "print the current user" },
    { "id",     cmd_id,     "print uid/gid of the current user" },
    { "users",  cmd_users,  "list accounts from /etc/passwd" },
    { "su",     cmd_su,     "switch user (asks for the password)" },
    { "jobs",   cmd_jobs,   "list running tasks" },
    { "wait",   cmd_wait,   "block until all tasks finish" },
    { "set",    cmd_set,    "set an environment variable (bare set lists)" },
    { "unset",  cmd_unset,  "remove an environment variable" },
    { "env",    cmd_env,    "list environment variables" },
    { "test",   cmd_test,   "check conditions (for scripts)" },
    { "[",      cmd_test,   "same as test" },
    { "clear",  cmd_clear,  "clear the screen" },
    { "reboot", cmd_reboot, "reboot the machine" },
    { "exit",   cmd_exit,   "halt the system" },
};

const int builtin_cmds_count =
    (int)(sizeof(builtin_cmds) / sizeof(builtin_cmds[0]));