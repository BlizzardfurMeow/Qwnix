/* cp - copy files (dest can be file or directory). */
#include "qwnix.h"
#include "ulib.h"

static int copy_file(const char *src, const char *dst)
{
    static char buf[4096];
    /* Open the source first: a read denial here means the copy never
     * starts, so no destination is created or touched. */
    int in = sys_open(src, O_RDONLY);
    if (in < 0) {
        uerr("cp", src, uerrmsg(in));
        return 1;
    }
    /* The kernel has no O_TRUNC: writes append. Start from a fresh file
     * so an existing destination is fully replaced, like real cp. */
    sys_unlink(dst);
    int out = sys_open(dst, O_WRONLY | O_CREAT);
    if (out < 0) {
        uerr("cp", dst, uerrmsg(out));
        sys_close(in);
        return 1;
    }

    int rc = 0;
    int n;
    while ((n = sys_read(in, buf, (int)sizeof(buf))) > 0) {
        if (sys_write(out, buf, n) != n) {
            uerr("cp", dst, "write error");
            rc = 1;
            break;
        }
    }
    if (n < 0) {
        uerr("cp", src, "read error");
        rc = 1;
    }

    sys_close(in);
    sys_close(out);
    return rc;
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        uerr("cp", "", "usage: cp SRC DEST");
        return 1;
    }

    const char *src = argv[1];
    const char *dst = argv[2];

    /* If dest is an existing directory, copy into it under basename. */
    stat_t st;
    if (sys_stat(dst, &st) == 0 && st.type == FS_TYPE_DIR) {
        char path[128];
        ucopy(path, dst, ulen(dst));
        path[ulen(dst)] = '/';
        const char *base = ubasename(src);
        ucopy(path + ulen(dst) + 1, base, ulen(base));
        path[ulen(dst) + 1 + ulen(base)] = 0;
        return copy_file(src, path);
    }

    return copy_file(src, dst);
}