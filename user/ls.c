/* ls - list directory contents.
 *
 * Default layout matches the builtin: column-major grid, colw = maxlen + 2,
 * 80-column terminal width, directories get a trailing "/", files print
 * their basename, empty dirs print "(empty)".
 *
 *   ls -l [PATH]   long format: -rwxr-xr-x  uid  gid  name
 *
 * sys_readdir returns [type byte][name][NUL], so the directory flag is
 * known without any extra stat() per child; -l additionally stats each
 * child for its mode/uid/gid. */
#include "qwnix.h"
#include "libc.h"
#include "ulib.h"

#define MAX_CHILDREN 64
#define NAME_MAX_LOCAL 48

static char names[MAX_CHILDREN][NAME_MAX_LOCAL];
static int  isdir[MAX_CHILDREN];

/* out = dir + "/" + name */
static void join_path(char *out, const char *dir, const char *name)
{
    strcpy(out, dir);
    strcat(out, "/");
    strcat(out, name);
}

/* out = "rwxrwxrwx" from the 9 permission bits */
static void mode_str(unsigned mode, char *out)
{
    static const char bits[] = "rwxrwxrwx";
    int k = 0;
    for (int b = 8; b >= 0; b--)
        out[k++] = (mode & (1u << b)) ? bits[b] : '-';
    out[k] = 0;
}

int main(int argc, char **argv)
{
    int long_fmt = 0;
    const char *path = ".";

    if (argc > 1 && ucmp(argv[1], "-l") == 0) {
        long_fmt = 1;
        path = (argc > 2) ? argv[2] : ".";
    } else if (argc > 1) {
        path = argv[1];
    }

    stat_t st;
    int r = sys_stat(path, &st);
    if (r != 0) {
        uerr("ls", path, uerrmsg(r));
        return 1;
    }

    if (st.type == FS_TYPE_FILE) {
        const char *base = path;
        for (const char *p = path; *p; p++)
            if (*p == '/')
                base = p + 1;
        sys_write(1, base, strlen(base));
        sys_write(1, "\n", 1);
        return 0;
    }

    int fd = sys_opendir(path);
    if (fd < 0) {
        uerr("ls", path, uerrmsg(fd));
        return 1;
    }

    int count = 0;
    int n;
    while (count < MAX_CHILDREN &&
           (n = sys_readdir(fd, names[count], NAME_MAX_LOCAL)) > 0) {
        isdir[count] = ((unsigned char)names[count][0] == FS_TYPE_DIR);
        /* Shift the name down past the type byte. */
        int nn = n - 1;
        for (int j = 0; j < nn; j++)
            names[count][j] = names[count][j + 1];
        names[count][nn] = 0;
        count++;
    }
    sys_close(fd);

    if (count == 0) {
        sys_write(1, "(empty)\n", 7);
        return 0;
    }

    if (long_fmt) {
        char full[128], ms[10], num[12];
        for (int i = 0; i < count; i++) {
            join_path(full, path, names[i]);
            unsigned mode = 0;
            int uid = 0, gid = 0;
            stat_t st2;
            if (sys_stat(full, &st2) == 0) {
                mode = st2.mode;
                uid = (int)st2.uid;
                gid = (int)st2.gid;
            }
            mode_str(mode, ms);
            if (isdir[i])
                ms[0] = 'd';
            sys_write(1, ms, 9);
            sys_write(1, " ", 1);
            sys_write(1, uitoa(uid, num), strlen(num));
            sys_write(1, "  ", 2);
            sys_write(1, uitoa(gid, num), strlen(num));
            sys_write(1, "  ", 2);
            sys_write(1, names[i], strlen(names[i]));
            if (isdir[i])
                sys_write(1, "/", 1);
            sys_write(1, "\n", 1);
        }
        return 0;
    }

    /* Column layout, like the builtin. */
    int maxlen = 0;
    for (int i = 0; i < count; i++) {
        int len = strlen(names[i]) + (isdir[i] ? 1 : 0);
        if (len > maxlen)
            maxlen = len;
    }

    int colw = maxlen + 2;
    int cols = 80 / colw;
    if (cols < 1)
        cols = 1;
    int rows = (count + cols - 1) / cols;

    for (int r2 = 0; r2 < rows; r2++) {
        for (int c = 0; c < cols; c++) {
            int idx = c * rows + r2;
            if (idx >= count)
                continue;
            sys_write(1, names[idx], strlen(names[idx]));
            if (isdir[idx])
                sys_write(1, "/", 1);
            int nlen = strlen(names[idx]) + (isdir[idx] ? 1 : 0);
            for (int p = nlen; p < colw; p++)
                sys_write(1, " ", 1);
        }
        sys_write(1, "\n", 1);
    }
    return 0;
}