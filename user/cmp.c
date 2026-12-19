/* cmp - compare two files byte by byte.
 *
 * Identical files produce no output (like real cmp - silence means
 * success). Differences are reported on stdout so shell redirection
 * captures them:
 *   "differs: byte N, line L, char C"   first differing byte (1-based)
 *   "EOF on FILE"                       FILE ended before the other */
#include "qwnix.h"
#include "libc.h"
#include "ulib.h"

int main(int argc, char **argv)
{
    if (argc != 3) {
        uerr("cmp", "", "usage: cmp FILE1 FILE2");
        return 1;
    }
    int f1 = sys_open(argv[1], O_RDONLY);
    if (f1 < 0) {
        uerr("cmp", argv[1], uerrmsg(f1));
        return 1;
    }
    int f2 = sys_open(argv[2], O_RDONLY);
    if (f2 < 0) {
        uerr("cmp", argv[2], uerrmsg(f2));
        sys_close(f1);
        return 1;
    }

    static char a[4096], b[4096];
    int off = 0;          /* bytes consumed so far */
    int line = 1, chr = 1;
    int rc = 0;

    for (;;) {
        int n1 = sys_read(f1, a, (int)sizeof(a));
        int n2 = sys_read(f2, b, (int)sizeof(b));
        if (n1 < 0 || n2 < 0) {
            uerr("cmp", n1 < 0 ? argv[1] : argv[2], "read error");
            rc = 1;
            break;
        }
        int m = n1 < n2 ? n1 : n2;
        int diff = -1;
        for (int j = 0; j < m; j++)
            if (a[j] != b[j]) {
                diff = j;
                break;
            }
        if (diff >= 0) {
            for (int j = 0; j < diff; j++) {
                if (a[j] == '\n') { line++; chr = 1; }
                else               { chr++; }
            }
            printf("differs: byte %d, line %d, char %d\n",
                   off + diff + 1, line, chr);
            rc = 1;
            break;
        }
        /* EOF handling per iteration: a read of 0 means that file is
         * exhausted. If exactly one is, the other still has (or had)
         * data - report EOF on the exhausted one. Both at 0 together
         * means identical. n1 < n2 must be caught HERE, not on the next
         * iteration: the longer file's extra bytes are already sitting
         * in its buffer, so the next reads would return 0 for both and
         * a shorter file would masquerade as identical. */
        if (n1 == 0 && n2 == 0)
            break;                     /* identical */
        if (n1 < n2) {
            printf("EOF on %s\n", argv[1]);
            rc = 1;
            break;
        }
        if (n2 < n1) {
            printf("EOF on %s\n", argv[2]);
            rc = 1;
            break;
        }
        for (int j = 0; j < m; j++) {
            if (a[j] == '\n') { line++; chr = 1; }
            else              { chr++; }
        }
        off += m;
    }

    sys_close(f1);
    sys_close(f2);
    return rc;
}