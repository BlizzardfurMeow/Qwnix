/* find - recursively list everything under a directory.
 *
 *   find DIR        prints DIR, then every entry beneath it as a full
 *                   path, one per line (directories before their
 *                   contents, like real find's pre-order walk).
 *                   Recursion stops at MAX_DEPTH levels. */
#include "qwnix.h"
#include "libc.h"
#include "ulib.h"

#define MAX_DEPTH      16
#define PATH_MAX_LOCAL 240

static void emit(const char *s)
{
    sys_write(1, s, strlen(s));
    sys_write(1, "\n", 1);
}

static void walk(const char *dir, int depth)
{
    char entry[64];
    int fd = sys_opendir(dir);
    if (fd < 0) {
        uerr("find", dir, uerrmsg(fd));
        return;
    }
    int n;
    while ((n = sys_readdir(fd, entry, (int)sizeof(entry))) > 0) {
        unsigned char type = (unsigned char)entry[0];
        int nn = n - 1;                 /* shift name past the type byte */
        for (int j = 0; j < nn; j++)
            entry[j] = entry[j + 1];
        entry[nn] = 0;
        if (strcmp(entry, ".") == 0 || strcmp(entry, "..") == 0)
            continue;
        int dl = strlen(dir);
        if (dl + 1 + nn >= PATH_MAX_LOCAL)
            continue;                   /* child path would not fit */
        char child[PATH_MAX_LOCAL];
        memcpy(child, dir, dl);
        if (dl > 0 && dir[dl - 1] != '/')
            child[dl++] = '/';
        memcpy(child + dl, entry, nn);
        child[dl + nn] = 0;
        emit(child);
        if (type == FS_TYPE_DIR && depth < MAX_DEPTH)
            walk(child, depth + 1);
    }
    sys_close(fd);
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        uerr("find", "", "usage: find DIR");
        return 1;
    }
    stat_t st;
    int r = sys_stat(argv[1], &st);
    if (r != 0) {
        uerr("find", argv[1], uerrmsg(r));
        return 1;
    }
    emit(argv[1]);                      /* the start path itself */
    if (st.type == FS_TYPE_DIR)
        walk(argv[1], 0);
    return 0;
}