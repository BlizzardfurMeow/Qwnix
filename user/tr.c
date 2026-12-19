/* tr - translate or delete characters: tr SET1 [SET2].
 *
 * Each SET1 character is replaced by the corresponding SET2 character;
 * with no SET2, SET1 characters are deleted (POSIX tr semantics - a
 * short SET2 is padded with its last character). SET strings support
 * the escapes \n \t \r and \\ . With no file arguments, stdin is
 * translated (so `cat f | tr a A` works); otherwise each file in turn. */
#include "qwnix.h"
#include "libc.h"
#include "ulib.h"

#define DEL 0x100   /* map value meaning "delete this byte" */

/* Expand simple backslash escapes from s into out (cap bytes); returns
 * the expanded length. */
static int expand(const char *s, char *out, int cap)
{
    int n = 0;
    for (int i = 0; s[i] && n < cap; i++) {
        if (s[i] == '\\' && s[i + 1]) {
            char c = s[++i];
            if (c == 'n')      out[n++] = '\n';
            else if (c == 't') out[n++] = '\t';
            else if (c == 'r') out[n++] = '\r';
            else               out[n++] = c;   /* \\ and anything else */
        } else {
            out[n++] = s[i];
        }
    }
    return n;
}

int main(int argc, char **argv)
{
    /* argv[0] is the program name, so: 2 args = SET1 (stdin),
     * 3 args = SET1 SET2 (stdin), 4+ = SET1 SET2 FILE... (files).
     * Delete mode with file operands is unreachable - a lone extra
     * argument is always taken as SET2, like real tr. */
    if (argc < 2) {
        uerr("tr", "", "usage: tr SET1 [SET2 [FILE...]]");
        return 1;
    }

    static char set1[256], set2[256];
    static short map[256];
    static char buf[4096];
    int n1 = expand(argv[1], set1, (int)sizeof(set1) - 1);
    int n2 = expand(argc > 2 ? argv[2] : "", set2, (int)sizeof(set2) - 1);
    if (n1 == 0) {
        uerr("tr", "", "empty SET1");
        return 1;
    }

    for (int i = 0; i < 256; i++)
        map[i] = (short)i;
    if (n2 == 0) {
        for (int i = 0; i < n1; i++)
            map[(unsigned char)set1[i]] = DEL;
    } else {
        for (int i = 0; i < n1; i++) {
            char c = (i < n2) ? set2[i] : set2[n2 - 1];
            map[(unsigned char)set1[i]] = (unsigned char)c;
        }
    }

    int rc = 0;
    int first_file = argc >= 4 ? 3 : -1;
    int nsrc = first_file >= 0 ? argc - 3 : 1;
    for (int s = 0; s < nsrc; s++) {
        int fd = 0;
        const char *nm = "";
        if (first_file >= 0) {
            nm = argv[first_file + s];
            fd = sys_open(nm, O_RDONLY);
            if (fd < 0) {
                uerr("tr", nm, uerrmsg(fd));
                rc = 1;
                continue;
            }
        }
        int n;
        while ((n = sys_read(fd, buf, (int)sizeof(buf))) > 0) {
            int w = 0;
            for (int j = 0; j < n; j++) {
                short m = map[(unsigned char)buf[j]];
                if (m != DEL)
                    buf[w++] = (char)m;
            }
            if (w > 0)
                sys_write(1, buf, w);
        }
        if (n < 0) {
            uerr("tr", nm, "read error");
            rc = 1;
        }
        if (first_file >= 0)
            sys_close(fd);
    }
    return rc;
}