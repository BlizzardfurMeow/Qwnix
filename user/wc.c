/* wc - count lines, words, and characters in files. */
#include "qwnix.h"
#include "libc.h"
#include "ulib.h"

int main(int argc, char **argv)
{
    if (argc < 2) {
        uerr("wc", "", "usage: wc FILE...");
        return 1;
    }

    static char buf[4096];
    int rc = 0;

    for (int i = 1; i < argc; i++) {
        int fd = sys_open(argv[i], O_RDONLY);
        if (fd < 0) {
            uerr("wc", argv[i], uerrmsg(fd));
            rc = 1;
            continue;
        }

        int lines = 0, words = 0, chars = 0;
        int in_word = 0;
        int n;
        while ((n = sys_read(fd, buf, (int)sizeof(buf))) > 0) {
            for (int j = 0; j < n; j++) {
                char c = buf[j];
                chars++;
                if (c == '\n') {
                    lines++;
                    in_word = 0;
                } else if (c == ' ' || c == '\t' || c == '\r') {
                    in_word = 0;
                } else if (!in_word) {
                    in_word = 1;
                    words++;
                }
            }
        }
        /* Trailing word without newline still counts (real wc behavior). */
        if (in_word) {
            /* already counted when first char seen */
        }
        if (n < 0) {
            uerr("wc", argv[i], "read error");
            rc = 1;
        }
        sys_close(fd);

        /* Output: "lines words chars path\n" */
        char num[16];
        sys_write(1, uitoa(lines, num), strlen(num));
        sys_write(1, " ", 1);
        sys_write(1, uitoa(words, num), strlen(num));
        sys_write(1, " ", 1);
        sys_write(1, uitoa(chars, num), strlen(num));
        sys_write(1, " ", 1);
        sys_write(1, argv[i], strlen(argv[i]));
        sys_write(1, "\n", 1);
    }
    return rc;
}