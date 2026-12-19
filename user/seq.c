/* seq - print a sequence of numbers, one per line:
 *   seq LAST              1 .. LAST step 1
 *   seq FIRST LAST        FIRST .. LAST step 1
 *   seq FIRST INCR LAST   FIRST .. LAST step INCR (may be negative) */
#include "qwnix.h"
#include "libc.h"
#include "ulib.h"

/* Parse a decimal integer (optional leading '-'); returns 0 on success. */
static int pnum(const char *s, int *out)
{
    int v = 0, neg = 0;
    if (*s == '-') {
        neg = 1;
        s++;
    }
    if (!*s)
        return -1;
    for (; *s; s++) {
        if (*s < '0' || *s > '9')
            return -1;
        v = v * 10 + (*s - '0');
    }
    *out = neg ? -v : v;
    return 0;
}

int main(int argc, char **argv)
{
    int first = 1, incr = 1, last = 0;

    if (argc == 2) {
        if (pnum(argv[1], &last)) {
            uerr("seq", argv[1], "bad number");
            return 1;
        }
    } else if (argc == 3) {
        if (pnum(argv[1], &first) || pnum(argv[2], &last)) {
            uerr("seq", "", "usage: seq FIRST LAST");
            return 1;
        }
    } else if (argc == 4) {
        if (pnum(argv[1], &first) || pnum(argv[2], &incr) ||
            pnum(argv[3], &last)) {
            uerr("seq", "", "usage: seq FIRST INCR LAST");
            return 1;
        }
    } else {
        uerr("seq", "", "usage: seq LAST | seq FIRST LAST | seq FIRST INCR LAST");
        return 1;
    }
    if (incr == 0) {
        uerr("seq", "", "increment must not be 0");
        return 1;
    }

    char num[16];
    if (incr > 0) {
        for (int v = first; v <= last; v += incr) {
            sys_write(1, uitoa(v, num), strlen(num));
            sys_write(1, "\n", 1);
        }
    } else {
        for (int v = first; v >= last; v += incr) {
            sys_write(1, uitoa(v, num), strlen(num));
            sys_write(1, "\n", 1);
        }
    }
    return 0;
}