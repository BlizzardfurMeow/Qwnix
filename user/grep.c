/* grep - print lines matching a substring. Exit 0 if found, 1 if not. */
#include "qwnix.h"
#include "libc.h"
#include "ulib.h"

int main(int argc, char **argv)
{
    if (argc < 3) {
        uerr("grep", "", "usage: grep PATTERN FILE");
        return 1;
    }

    const char *pat = argv[1];
    const char *path = argv[2];
    int fd = sys_open(path, O_RDONLY);
    if (fd < 0) {
        uerr("grep", path, uerrmsg(fd));
        return 2;
    }

    static char buf[4096];
    static char line[1024];
    int linelen = 0;
    int found = 0;
    int n;

    while ((n = sys_read(fd, buf, (int)sizeof(buf))) > 0) {
        for (int j = 0; j < n; j++) {
            char c = buf[j];
            if (c == '\n') {
                line[linelen] = 0;
                if (strstr(line, pat)) {
                    sys_write(1, line, linelen);
                    sys_write(1, "\n", 1);
                    found = 1;
                }
                linelen = 0;
            } else if (linelen < (int)sizeof(line) - 1) {
                line[linelen++] = c;
                if (linelen >= (int)sizeof(line) - 1) {
                    /* Overlong line: treat as one line, flush. */
                    line[linelen] = 0;
                    if (strstr(line, pat)) {
                        sys_write(1, line, linelen);
                        sys_write(1, "\n", 1);
                        found = 1;
                    }
                    linelen = 0;
                }
            }
        }
    }

    /* Flush any unterminated final line. */
    if (linelen > 0) {
        line[linelen] = 0;
        if (strstr(line, pat)) {
            sys_write(1, line, linelen);
            sys_write(1, "\n", 1);
            found = 1;
        }
    }

    sys_close(fd);
    return found ? 0 : 1;
}