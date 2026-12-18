/* chown - change the owner (and group) of files.
 *
 *   chown UID:GID FILE...
 *
 * Only root may change ownership; anyone else gets EPERM. */
#include "qwnix.h"
#include "ulib.h"

static int parse_id(const char *s, int *out)
{
    int v = 0;
    if (!s[0])
        return -1;
    for (const char *p = s; *p; p++) {
        if (*p < '0' || *p > '9')
            return -1;
        v = v * 10 + (*p - '0');
        if (v > 65535)
            return -1;
    }
    *out = v;
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        uerr("chown", "", "usage: chown UID:GID FILE...");
        return 1;
    }

    /* split "UID:GID" once, before the file loop */
    const char *spec = argv[1];
    const char *colon = ustr(spec, ":");
    if (!colon || !colon[1]) {
        uerr("chown", spec, "usage: chown UID:GID FILE...");
        return 1;
    }

    char ubuf[8], gbuf[8];
    int ul = (int)(colon - spec);
    ucopy(ubuf, spec, ul);
    ubuf[ul] = 0;
    const char *gs = colon + 1;
    ucopy(gbuf, gs, ulen(gs));
    gbuf[ulen(gs)] = 0;

    int uid, gid;
    if (parse_id(ubuf, &uid) != 0 || parse_id(gbuf, &gid) != 0) {
        uerr("chown", spec, "UID:GID must be numeric");
        return 1;
    }

    int rc = 0;
    for (int i = 2; i < argc; i++) {
        int r = sys_chown(argv[i], uid, gid);
        if (r != 0) {
            uerr("chown", argv[i], uerrmsg(r));
            rc = 1;
        }
    }
    return rc;
}