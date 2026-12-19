/* cat - concatenate and print files. */
#include "qwnix.h"
#include "libc.h"
#include "ulib.h"

int main(int argc, char **argv)
{
    static char buf[4096];
    int rc = 0;

    /* No file arguments: copy stdin to stdout. This is standard cat
     * behavior and is what makes `cmd | cat` work - stdin (fd 0) is fed
     * by the shell's input pipe. */
    if (argc < 2) {
        int n;
        while ((n = sys_read(0, buf, (int)sizeof(buf))) > 0)
            sys_write(1, buf, n);
        return 0;
    }

    for (int i = 1; i < argc; i++) {
        int fd = sys_open(argv[i], O_RDONLY);
        if (fd < 0) {
            uerr("cat", argv[i], uerrmsg(fd));
            rc = 1;
            continue;
        }
        int n;
        while ((n = sys_read(fd, buf, (int)sizeof(buf))) > 0)
            sys_write(1, buf, n);
        if (n < 0) {
            uerr("cat", argv[i], "read error");
            rc = 1;
        }
        sys_close(fd);
    }
    return rc;
}