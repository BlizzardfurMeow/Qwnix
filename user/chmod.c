/* chmod - change the permission bits of files.
 *
 *   chmod MODE FILE...
 *
 * MODE is octal, e.g. 755 (rwxr-xr-x) or 600 (rw-------). Root or the
 * file's owner may change the mode; anyone else gets EPERM. */
#include "qwnix.h"
#include "ulib.h"

int main(int argc, char **argv)
{
    if (argc < 3) {
        uerr("chmod", "", "usage: chmod MODE FILE...");
        return 1;
    }

    /* parse the octal mode (max 4 digits, 0-7 each) */
    unsigned mode = 0;
    const char *m = argv[1];
    if (!m[0] || ulen(m) > 4) {
        uerr("chmod", m, "mode must be octal (0-7777)");
        return 1;
    }
    for (const char *p = m; *p; p++) {
        if (*p < '0' || *p > '7') {
            uerr("chmod", m, "mode must be octal (0-7777)");
            return 1;
        }
        mode = mode * 8 + (unsigned)(*p - '0');
    }
    if (mode > 07777u) {
        uerr("chmod", m, "mode must be octal (0-7777)");
        return 1;
    }

    int rc = 0;
    for (int i = 2; i < argc; i++) {
        int r = sys_chmod(argv[i], mode);
        if (r != 0) {
            uerr("chmod", argv[i], uerrmsg(r));
            rc = 1;
        }
    }
    return rc;
}