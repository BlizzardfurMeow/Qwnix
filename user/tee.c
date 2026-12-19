/* tee - copy stdin to stdout and to each named file.
 *
 * Files are created or truncated (no append mode). With no pipe feeding
 * stdin, the console is read - the same contract as cat. */
#include "qwnix.h"
#include "libc.h"
#include "ulib.h"

#define MAX_TEE 8

int main(int argc, char **argv)
{
    if (argc < 2) {
        uerr("tee", "", "usage: tee FILE...");
        return 1;
    }

    int fds[MAX_TEE];
    int nf = 0;
    int rc = 0;
    for (int i = 1; i < argc; i++) {
        if (nf == MAX_TEE) {
            uerr("tee", argv[i], "too many files");
            rc = 1;
            continue;
        }
        int fd = sys_open(argv[i], O_WRONLY | O_CREAT);
        if (fd < 0) {
            uerr("tee", argv[i], uerrmsg(fd));
            rc = 1;
            continue;
        }
        fds[nf++] = fd;
    }

    static char buf[4096];
    int n;
    while ((n = sys_read(0, buf, (int)sizeof(buf))) > 0) {
        if (sys_write(1, buf, n) < 0)
            rc = 1;
        for (int i = 0; i < nf; i++)
            if (sys_write(fds[i], buf, n) < 0)
                rc = 1;
    }
    if (n < 0) {
        uerr("tee", "", "read error");
        rc = 1;
    }
    for (int i = 0; i < nf; i++)
        sys_close(fds[i]);
    return rc;
}