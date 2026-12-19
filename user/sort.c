/* sort - sort the lines of text.
 *
 * With no file arguments, reads stdin (so `cat f | sort` works);
 * otherwise concatenates the listed files and sorts them together,
 * like real sort. Lines are compared with strcmp. The whole input is
 * held in memory (STORE bytes, MAXLINES lines); larger input is an error. */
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
    int total = 0;
    int rc = 0;

    /* Gather all input into store. */
    if (argc < 2) {
        int n;
        while ((n = sys_read(0, buf, (int)sizeof(buf))) > 0) {
            if (total + n > STORE) {
                uerr("sort", "", "input too large");
                return 1;
            }
            memcpy(store + total, buf, n);
            total += n;
        }
        if (n < 0) {
            uerr("sort", "", "read error");
            return 1;
        }
    } else {
        for (int i = 1; i < argc; i++) {
            int fd = sys_open(argv[i], O_RDONLY);
            if (fd < 0) {
                uerr("sort", argv[i], uerrmsg(fd));
                rc = 1;
                continue;
            }
            int n;
            while ((n = sys_read(fd, buf, (int)sizeof(buf))) > 0) {
                if (total + n > STORE) {
                    uerr("sort", argv[i], "input too large");
                    sys_close(fd);
                    return 1;
                }
                memcpy(store + total, buf, n);
                total += n;
            }
            if (n < 0) {
                uerr("sort", argv[i], "read error");
                rc = 1;
            }
            sys_close(fd);
        }
    }

    /* Split store in place into NUL-terminated lines. */
    int nl = 0;
    int i = 0;
    while (i < total && nl < MAXLINES) {
        int j = i;
        while (j < total && store[j] != '\n')
            j++;
        lp[nl++] = store + i;
        if (j >= total)
            break;          /* last line has no trailing newline */
        store[j] = '\0';
        i = j + 1;
    }

    /* Insertion sort on the line pointers (fine at test sizes). */
    for (int a = 1; a < nl; a++) {
        char *v = lp[a];
        int b = a - 1;
        while (b >= 0 && strcmp(lp[b], v) > 0) {
            lp[b + 1] = lp[b];
            b--;
        }
        lp[b + 1] = v;
    }

    for (int a = 0; a < nl; a++) {
        sys_write(1, lp[a], strlen(lp[a]));
        sys_write(1, "\n", 1);
    }
    return rc;
}