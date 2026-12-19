/* uniq - filter out repeated adjacent lines.
 *
 * With no file arguments, reads stdin (so `sort f | uniq` works);
 * otherwise each file is processed in turn, with the "previous line"
 * memory reset per file. Only adjacent duplicates are collapsed, like
 * real uniq (sort first for full dedup). */
#include "qwnix.h"
#include "libc.h"
#include "ulib.h"

#define STORE    65536
#define MAXLINES 4096

/* Read all of fd into store; returns bytes, -1 read error, -2 too big. */
static int gather(int fd, char *store, int cap)
{
    static char buf[4096];
    int total = 0, n;
    while ((n = sys_read(fd, buf, (int)sizeof(buf))) > 0) {
        if (total + n > cap)
            return -2;
        memcpy(store + total, buf, n);
        total += n;
    }
    return n < 0 ? -1 : total;
}

/* Split store in place into NUL-terminated lines; returns line count. */
static int split(char *store, int total, char **lp, int maxl)
{
    int nl = 0, i = 0;
    while (i < total && nl < maxl) {
        int j = i;
        while (j < total && store[j] != '\n')
            j++;
        lp[nl++] = store + i;
        if (j >= total)
            break;
        store[j] = '\0';
        i = j + 1;
    }
    return nl;
}

int main(int argc, char **argv)
{
    static char store[STORE];
    static char *lp[MAXLINES];
    int rc = 0;
    int nsrc = argc < 2 ? 1 : argc - 1;

    for (int i = 0; i < nsrc; i++) {
        int fd = 0;
        const char *nm = "";
        if (argc >= 2) {
            nm = argv[i + 1];
            fd = sys_open(nm, O_RDONLY);
            if (fd < 0) {
                uerr("uniq", nm, uerrmsg(fd));
                rc = 1;
                continue;
            }
        }
        int total = gather(fd, store, (int)sizeof(store));
        if (total < 0) {
            uerr("uniq", nm, total == -2 ? "input too large" : "read error");
            rc = 1;
        } else {
            int nl = split(store, total, lp, MAXLINES);
            for (int a = 0; a < nl; a++) {
                if (a == 0 || strcmp(lp[a - 1], lp[a]) != 0) {
                    sys_write(1, lp[a], strlen(lp[a]));
                    sys_write(1, "\n", 1);
                }
            }
        }
        if (argc >= 2)
            sys_close(fd);
    }
    return rc;
}