/* cat - concatenate and print files. */
#include "qwnix.h"
#include "ulib.h"

int main(int argc, char **argv)
{
    if (argc < 2) {
        uerr("cat", "", "usage: cat FILE...");
        return 1;
    }

    static char buf[4096];
    int rc = 0;

    for (int i = 1; i < argc; i++) {
        int fd = sys_open(argv[i], O_RDONLY);
        if (fd < 0) {
            uerr("cat", argv[i], "No such file or directory");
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