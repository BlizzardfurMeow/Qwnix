/* head - print the first N lines of a file (default 10).
 * Usage: head [-n N] FILE   or   head -N FILE */
#include "qwnix.h"
#include "libc.h"
#include "ulib.h"

static int parse_count(int argc, char **argv, int *out_idx)
{
    int count = 10;
    int i = 1;
    if (i < argc && argv[i][0] == '-') {
        if (!strncmp(argv[i], "-n", 2)) {
            i++;
            if (i < argc) {
                int v = 0;
                const char *p = argv[i];
                if (*p >= '0' && *p <= '9') {
                    while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
                    count = v;
                }
                i++;
            }
        } else {
            const char *p = argv[i] + 1;
            int v = 0;
            if (*p >= '0' && *p <= '9') {
                while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
                count = v;
            }
            i++;
        }
    }
    if (count <= 0) count = 10;
    *out_idx = i;
    return count;
}

int main(int argc, char **argv)
{
    int idx;
    int count = parse_count(argc, argv, &idx);
    if (idx >= argc) {
        uerr("head", "", "usage: head [-n N] FILE");
        return 1;
    }

    int fd = sys_open(argv[idx], O_RDONLY);
    if (fd < 0) {
        uerr("head", argv[idx], uerrmsg(fd));
        return 1;
    }

    static char buf[4096];
    int lines = 0;
    int rc = 0;
    int n;
    while ((n = sys_read(fd, buf, (int)sizeof(buf))) > 0 && lines < count) {
        for (int j = 0; j < n; j++) {
            if (lines >= count) break;
            if (buf[j] == '\n') lines++;
            sys_write(1, &buf[j], 1);
        }
    }
    if (n < 0) {
        uerr("head", argv[idx], "read error");
        rc = 1;
    }
    sys_close(fd);
    return rc;
}