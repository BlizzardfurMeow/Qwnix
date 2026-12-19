/* rev - reverse each line character by character.
 *
 * With no file arguments, reads stdin (so `echo abc | rev` works);
 * otherwise each file in turn. Line order is preserved; only the
 * characters within each line are reversed. */
#include "qwnix.h"
#include "libc.h"
#include "ulib.h"

#define STORE    65536
#define MAXLINES 4096

int main(int argc, char **argv)
{
    static char store[STORE];
    static char *lp[MAXLINES];
    static char buf[4096];
    int rc = 0;

    for (int s = 0; s < (argc < 2 ? 1 : argc - 1); s++) {
        int fd = 0;
        const char *nm = "";
        if (argc >= 2) {
            nm = argv[s + 1];
            fd = sys_open(nm, O_RDONLY);
            if (fd < 0) {
                uerr("rev", nm, uerrmsg(fd));
                rc = 1;
                continue;
            }
        }

        /* Gather one source, split in place, reverse each line. */
        int total = 0;
        int n;
        int bad = 0;
        while ((n = sys_read(fd, buf, (int)sizeof(buf))) > 0) {
            if (total + n > STORE) {
                uerr("rev", nm, "input too large");
                bad = 1;
                break;
            }
            memcpy(store + total, buf, n);
            total += n;
        }
        if (n < 0) {
            uerr("rev", nm, "read error");
            bad = 1;
        }
        if (!bad) {
            int nl = 0;
            int i = 0;
            while (i < total && nl < MAXLINES) {
                int j = i;
                while (j < total && store[j] != '\n')
                    j++;
                lp[nl++] = store + i;
                if (j >= total)
                    break;
                store[j] = '\0';
                i = j + 1;
            }
            for (int a = 0; a < nl; a++) {
                char *ln = lp[a];
                int len = strlen(ln);
                for (int x = 0, y = len - 1; x < y; x++, y--) {
                    char t = ln[x];
                    ln[x] = ln[y];
                    ln[y] = t;
                }
                sys_write(1, ln, len);
                sys_write(1, "\n", 1);
            }
        }
        if (argc >= 2)
            sys_close(fd);
        if (bad)
            rc = 1;
    }
    return rc;
}