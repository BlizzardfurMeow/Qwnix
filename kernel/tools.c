/* Built-in unix-style tools for the Qwnix shell. */

#include "shell.h"
#include "console.h"
#include "disk.h"
#include "fs.h"
#include "io.h"
#include "rtc.h"
#include "string.h"
#include "types.h"

#define PATH_MAX_LOCAL 160

/* The full-screen editor, defined in editor.c */
int cmd_edit(int argc, char **argv);

static int cwd(void)
{
    return shell_get_cwd();
}

/* ---------- helpers ---------- */

static const char *basename_of(const char *path)
{
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

static void err(const char *tool, const char *arg, const char *msg)
{
    kprintf("%s: %s: %s\n", tool, arg, msg);
}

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

    kprintf("\nPrograms stored in the filesystem can be run by path,\n"
            "e.g. /scripts/hello.sh  (or by bare name via /bin, /scripts).\n"
            "Redirection: > truncates a file, >> appends.\n"
            "Quotes: \"words with spaces\" stay one argument.\n"
            "The filesystem is disk-backed: files survive reboot.\n"
            "Editor keys: arrows move, Enter new line, Ctrl-S save,\n"
            "Ctrl-Q or Esc quit.\n");
    return 0;
}

/* ---------- ls ---------- */

int cmd_ls(int argc, char **argv)
{
    const char *path = (argc > 1) ? argv[1] : ".";
    int node = fs_resolve(path, cwd());

    if (node < 0) {
        err("ls", path, "No such file or directory");
        return 1;
    }

    if (fs_type(node) == FS_TYPE_FILE) {
        kprintf("%s\n", basename_of(path));
        return 0;
    }

    int count = fs_count_children(node);
    if (count == 0) {
        kprintf("(empty)\n");
        return 0;
    }

    /* Column layout, like real ls */
    int maxlen = 0;
    for (int i = 0; i < count; i++) {
        int len = strlen(fs_name(fs_child(node, i)));
        if (len > maxlen)
            maxlen = len;
    }

    int colw = maxlen + 2;
    int cols = 80 / colw;
    if (cols < 1)
        cols = 1;
    int rows = (count + cols - 1) / cols;

    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            int idx = c * rows + r;
            if (idx >= count)
                continue;
            int child = fs_child(node, idx);
            const char *name = fs_name(child);

            if (fs_type(child) == FS_TYPE_DIR) {
                char buf[FS_MAX_NAME + 2];
                strcpy(buf, name);
                strcat(buf, "/");
                name = buf;
            }
            kprintf("%s", name);
            int nlen = strlen(name);
            for (int p = nlen; p < colw; p++)
                kprintf(" ");
        }
        kprintf("\n");
    }
    return 0;
}

/* ---------- cd / pwd ---------- */

int cmd_cd(int argc, char **argv)
{
    const char *path = (argc > 1) ? argv[1] : "/";
    int node = fs_resolve(path, cwd());

    if (node < 0) {
        err("cd", path, "No such file or directory");
        return 1;
    }
    if (fs_type(node) != FS_TYPE_DIR) {
        err("cd", path, "Not a directory");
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

/* ---------- cat ---------- */

int cmd_cat(int argc, char **argv)
{
    if (argc < 2) {
        err("cat", "", "usage: cat FILE...");
        return 1;
    }

    static char buf[4096];
    int rc = 0;

    for (int i = 1; i < argc; i++) {
        int node = fs_resolve(argv[i], cwd());
        if (node < 0) {
            err("cat", argv[i], "No such file or directory");
            rc = 1;
            continue;
        }
        if (fs_type(node) != FS_TYPE_FILE) {
            err("cat", argv[i], "Is a directory");
            rc = 1;
            continue;
        }

        int size = fs_size(node);
        if (size > (int)sizeof(buf)) {
            err("cat", argv[i], "file too large");
            rc = 1;
            continue;
        }
        int n = fs_read_file(node, buf, size);
        if (n > 0)
            console_write(buf, n);
    }
    return rc;
}

/* ---------- echo ---------- */

int cmd_echo(int argc, char **argv)
{
    for (int i = 1; i < argc; i++) {
        if (i > 1)
            console_puts(" ");
        console_puts(argv[i]);
    }
    console_puts("\n");
    return 0;
}

/* ---------- mkdir / rmdir ---------- */

int cmd_mkdir(int argc, char **argv)
{
    if (argc < 2) {
        err("mkdir", "", "usage: mkdir DIR...");
        return 1;
    }

    int rc = 0;
    for (int i = 1; i < argc; i++) {
        char name[FS_MAX_NAME];
        int parent = fs_resolve_parent(argv[i], cwd(), name);

        if (parent < 0 || !name[0]) {
            err("mkdir", argv[i], "No such file or directory");
            rc = 1;
            continue;
        }
        if (fs_mkdir(parent, name) < 0) {
            err("mkdir", argv[i], "cannot create");
            rc = 1;
        }
    }
    return rc;
}

int cmd_rmdir(int argc, char **argv)
{
    if (argc < 2) {
        err("rmdir", "", "usage: rmdir DIR...");
        return 1;
    }

    int rc = 0;
    for (int i = 1; i < argc; i++) {
        int node = fs_resolve(argv[i], cwd());
        if (node < 0) {
            err("rmdir", argv[i], "No such file or directory");
            rc = 1;
            continue;
        }
        if (fs_type(node) != FS_TYPE_DIR) {
            err("rmdir", argv[i], "Not a directory");
            rc = 1;
            continue;
        }
        if (fs_remove(node) < 0) {
            err("rmdir", argv[i], "Directory not empty");
            rc = 1;
        }
    }
    return rc;
}

/* ---------- touch / rm ---------- */

int cmd_touch(int argc, char **argv)
{
    if (argc < 2) {
        err("touch", "", "usage: touch FILE...");
        return 1;
    }

    int rc = 0;
    for (int i = 1; i < argc; i++) {
        char name[FS_MAX_NAME];
        int parent = fs_resolve_parent(argv[i], cwd(), name);

        if (parent < 0 || !name[0]) {
            err("touch", argv[i], "No such file or directory");
            rc = 1;
            continue;
        }

        int node = fs_find_child(parent, name);
        if (node < 0) {
            node = fs_create_file(parent, name);
            if (node < 0) {
                err("touch", argv[i], "cannot create");
                rc = 1;
            }
        }
        /* existing files keep their contents, like real touch */
    }
    return rc;
}

int cmd_rm(int argc, char **argv)
{
    if (argc < 2) {
        err("rm", "", "usage: rm FILE...");
        return 1;
    }

    int rc = 0;
    for (int i = 1; i < argc; i++) {
        int node = fs_resolve(argv[i], cwd());
        if (node < 0) {
            err("rm", argv[i], "No such file or directory");
            rc = 1;
            continue;
        }
        if (fs_type(node) != FS_TYPE_FILE) {
            err("rm", argv[i], "Is a directory (use rmdir)");
            rc = 1;
            continue;
        }
        fs_remove(node);
    }
    return rc;
}

/* ---------- cp / mv ---------- */

int cmd_cp(int argc, char **argv)
{
    if (argc < 3) {
        err("cp", "", "usage: cp SRC DEST");
        return 1;
    }

    int src = fs_resolve(argv[1], cwd());
    if (src < 0) {
        err("cp", argv[1], "No such file or directory");
        return 1;
    }
    if (fs_type(src) != FS_TYPE_FILE) {
        err("cp", argv[1], "Is a directory");
        return 1;
    }

    /* If DEST is an existing directory, copy into it under the same name */
    int dst_node = fs_resolve(argv[2], cwd());
    if (dst_node >= 0 && fs_type(dst_node) == FS_TYPE_DIR) {
        if (fs_copy(src, dst_node, basename_of(argv[1])) < 0) {
            err("cp", argv[2], "cannot copy");
            return 1;
        }
        return 0;
    }

    char name[FS_MAX_NAME];
    int parent = fs_resolve_parent(argv[2], cwd(), name);
    if (parent < 0 || !name[0]) {
        err("cp", argv[2], "No such file or directory");
        return 1;
    }
    if (fs_copy(src, parent, name) < 0) {
        err("cp", argv[2], "cannot copy");
        return 1;
    }
    return 0;
}

int cmd_mv(int argc, char **argv)
{
    if (argc < 3) {
        err("mv", "", "usage: mv SRC DEST");
        return 1;
    }

    /* ext2 inodes carry no parent pointer, so a move is expressed as
     * (source parent, source name) -> (dest parent, dest name) */
    char srcname[FS_MAX_NAME];
    int src_parent = fs_resolve_parent(argv[1], cwd(), srcname);
    if (src_parent < 0 || !srcname[0]) {
        err("mv", argv[1], "No such file or directory");
        return 1;
    }
    int src = fs_find_child(src_parent, srcname);
    if (src < 0 || src == FS_ROOT_INO) {
        err("mv", argv[1], "No such file or directory");
        return 1;
    }

    int dst_node = fs_resolve(argv[2], cwd());
    if (dst_node >= 0 && fs_type(dst_node) == FS_TYPE_DIR) {
        if (fs_move(src_parent, srcname, dst_node,
                    basename_of(argv[1])) < 0) {
            err("mv", argv[2], "cannot move");
            return 1;
        }
        return 0;
    }

    char name[FS_MAX_NAME];
    int parent = fs_resolve_parent(argv[2], cwd(), name);
    if (parent < 0 || !name[0]) {
        err("mv", argv[2], "No such file or directory");
        return 1;
    }
    if (fs_move(src_parent, srcname, parent, name) < 0) {
        err("mv", argv[2], "cannot move");
        return 1;
    }
    return 0;
}

/* ---------- wc / grep / head / tail ---------- */

/* Shared scratch buffer for the text tools (single-tasking kernel) */
static char tool_buf[16384];

/* Resolve+read a file into tool_buf. Returns size, or -1 (message printed). */
static int read_tool_file(const char *tool, const char *path)
{
    int node = fs_resolve(path, cwd());
    if (node < 0) {
        err(tool, path, "No such file or directory");
        return -1;
    }
    if (fs_type(node) != FS_TYPE_FILE) {
        err(tool, path, "Is a directory");
        return -1;
    }
    int size = fs_size(node);
    if (size >= (int)sizeof(tool_buf)) {
        err(tool, path, "file too large");
        return -1;
    }
    int n = fs_read_file(node, tool_buf, size);
    tool_buf[n] = 0;
    return n;
}

int cmd_wc(int argc, char **argv)
{
    if (argc < 2) {
        err("wc", "", "usage: wc FILE...");
        return 1;
    }

    int rc = 0;
    for (int i = 1; i < argc; i++) {
        int n = read_tool_file("wc", argv[i]);
        if (n < 0) {
            rc = 1;
            continue;
        }
        int lines = 0, words = 0, inword = 0;
        for (int j = 0; j < n; j++) {
            char c = tool_buf[j];
            if (c == '\n')
                lines++;
            if (c == ' ' || c == '\t' || c == '\n')
                inword = 0;
            else if (!inword) {
                inword = 1;
                words++;
            }
        }
        kprintf("%d %d %d %s\n", lines, words, n, argv[i]);
    }
    return rc;
}

int cmd_grep(int argc, char **argv)
{
    if (argc < 3) {
        err("grep", "", "usage: grep PATTERN FILE");
        return 1;
    }

    int n = read_tool_file("grep", argv[2]);
    if (n < 0)
        return 1;

    int found = 0;
    for (int i = 0; i < n; ) {
        int j = i;
        while (j < n && tool_buf[j] != '\n')
            j++;

        char term = tool_buf[j];
        tool_buf[j] = 0;                       /* NUL-terminate the line */
        if (strstr(tool_buf + i, argv[1])) {
            found = 1;
            kprintf("%s\n", tool_buf + i);
        }
        tool_buf[j] = term;

        i = j + 1;
    }
    return found ? 0 : 1;
}

/* Parse [-n N] or [-N] before the file argument. Returns the count and
 * advances *idx past the option arguments. */
static int parse_count(int argc, char **argv, int *idx)
{
    int count = 10;
    if (*idx < argc - 1) {
        char *a = argv[*idx];
        if (a[0] == '-') {
            if (a[1] == 'n' && a[2] == 0 && *idx + 2 <= argc - 1) {
                count = 0;
                char *p = argv[*idx + 1];
                while (*p >= '0' && *p <= '9')
                    count = count * 10 + (*p++ - '0');
                *idx += 2;
            } else {
                count = 0;
                char *p = a + 1;
                while (*p >= '0' && *p <= '9')
                    count = count * 10 + (*p++ - '0');
                *idx += 1;
            }
        }
    }
    if (count <= 0)
        count = 10;
    return count;
}

static int count_lines(const char *d, int n)
{
    int t = 0;
    for (int i = 0; i < n; i++)
        if (d[i] == '\n')
            t++;
    if (n > 0 && d[n - 1] != '\n')
        t++;
    return t;
}

/* Print line indices [first, first+count) of the buffer. */
static void print_line_range(char *d, int n, int first, int count)
{
    int li = 0, i = 0, printed = 0;

    while (i < n && printed < count) {
        int j = i;
        while (j < n && d[j] != '\n')
            j++;
        if (li >= first) {
            char term = d[j];
            d[j] = 0;
            kprintf("%s\n", d + i);
            d[j] = term;
            printed++;
        }
        li++;
        i = j + 1;
    }
}

int cmd_head(int argc, char **argv)
{
    int idx = 1;
    int count = parse_count(argc, argv, &idx);

    if (idx >= argc) {
        err("head", "", "usage: head [-n N] FILE");
        return 1;
    }
    int n = read_tool_file("head", argv[idx]);
    if (n < 0)
        return 1;

    print_line_range(tool_buf, n, 0, count);
    return 0;
}

int cmd_tail(int argc, char **argv)
{
    int idx = 1;
    int count = parse_count(argc, argv, &idx);

    if (idx >= argc) {
        err("tail", "", "usage: tail [-n N] FILE");
        return 1;
    }
    int n = read_tool_file("tail", argv[idx]);
    if (n < 0)
        return 1;

    int total = count_lines(tool_buf, n);
    int first = total - count;
    if (first < 0)
        first = 0;
    print_line_range(tool_buf, n, first, count);
    return 0;
}

/* ---------- date / df / format ---------- */

int cmd_date(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    int y, mo, d, h, mi, s;
    if (rtc_read(&y, &mo, &d, &h, &mi, &s) < 0) {
        err("date", "", "RTC unavailable");
        return 1;
    }

    static const char *wdays[] = {
        "Sunday", "Monday", "Tuesday", "Wednesday",
        "Thursday", "Friday", "Saturday"
    };
    static const char *mons[] = {
        "Jan", "Feb", "Mar", "Apr", "May", "Jun",
        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
    };

    /* Sakamoto's algorithm: day of week, 0 = Sunday */
    static const int tbl[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    int yy = y;
    if (mo < 1 || mo > 12)
        mo = 1;
    if (mo < 3)
        yy--;
    int wd = (yy + yy / 4 - yy / 100 + yy / 400 + tbl[mo - 1] + d) % 7;

    kprintf("%s %s %2d %02d:%02d:%02d %04d\n",
            wdays[wd], mons[mo - 1], d, h, mi, s, y);
    return 0;
}

int cmd_df(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    int used = fs_blocks_used();
    int total = fs_blocks_total();
    int pct = total ? (used * 100) / total : 0;

    kprintf("Filesystem / (ext2 on %s)\n", disk_name());
    kprintf("     data: %d / %d KiB blocks (%d%% used)\n", used, total, pct);
    kprintf("   inodes: %d / %d\n", fs_inodes_used(), fs_inodes_total());
    kprintf("     disk: changes written through, survive reboot\n");
    return 0;
}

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

/* ---------- misc ---------- */

int cmd_uname(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    kprintf("Qwnix 0.2 i686\n");
    return 0;
}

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

/* ---------- command table ---------- */

const cmd_t builtin_cmds[] = {
    { "help",   cmd_help,   "show this help" },
    { "ls",     cmd_ls,     "list directory contents" },
    { "cd",     cmd_cd,     "change directory" },
    { "pwd",    cmd_pwd,    "print working directory" },
    { "cat",    cmd_cat,    "concatenate and print files" },
    { "edit",   cmd_edit,   "full-screen text editor" },
    { "echo",   cmd_echo,   "write arguments to a file or screen" },
    { "mkdir",  cmd_mkdir,  "create directories" },
    { "rmdir",  cmd_rmdir,  "remove empty directories" },
    { "touch",  cmd_touch,  "create empty files" },
    { "rm",     cmd_rm,     "remove files" },
    { "cp",     cmd_cp,     "copy files" },
    { "mv",     cmd_mv,     "move/rename files" },
    { "wc",     cmd_wc,     "count lines, words, characters" },
    { "grep",   cmd_grep,   "print lines matching a pattern" },
    { "head",   cmd_head,   "print the first lines of a file" },
    { "tail",   cmd_tail,   "print the last lines of a file" },
    { "date",   cmd_date,   "print the date and time (RTC clock)" },
    { "df",     cmd_df,     "report filesystem space" },
    { "format", cmd_format, "rebuild the filesystem (ERASES everything)" },
    { "uname",  cmd_uname,  "print system name" },
    { "clear",  cmd_clear,  "clear the screen" },
    { "reboot", cmd_reboot, "reboot the machine" },
    { "exit",   cmd_exit,   "halt the system" },
};

const int builtin_cmds_count =
    (int)(sizeof(builtin_cmds) / sizeof(builtin_cmds[0]));