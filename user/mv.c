/* mv - move/rename files (dest can be file or directory). */
#include "qwnix.h"
#include "ulib.h"

int main(int argc, char **argv)
{
    if (argc < 3) {
        uerr("mv", "", "usage: mv SRC DEST");
        return 1;
    }

    const char *src = argv[1];
    const char *dst = argv[2];

    /* If dest is an existing directory, move into it under basename. */
    stat_t st;
    if (sys_stat(dst, &st) == 0 && st.type == FS_TYPE_DIR) {
        char path[128];
        ucopy(path, dst, ulen(dst));
        path[ulen(dst)] = '/';
        const char *base = ubasename(src);
        ucopy(path + ulen(dst) + 1, base, ulen(base));
        path[ulen(dst) + 1 + ulen(base)] = 0;
        dst = path;
    }

    int r = sys_rename(src, dst);
    if (r != 0) {
        uerr("mv", src, uerrmsg(r));
        return 1;
    }
    return 0;
}