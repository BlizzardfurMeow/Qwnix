/* probe - exercises the int 0x81 syscall surface and records the
 * results in a filesystem file so the kernel selftest can verify them
 * without capturing console output.
 *
 * Run as:  /bin/probe xyz
 * Writes /tmp/probe.out:  "probe-ok\nargv=xyz\nread-ok\n"
 * Also creates /tmp/probedir (mkdir syscall).
 *
 * Exit codes: 0 = all good, 2/3/4 = a syscall failed where it should
 * not have, 5 = read-back mismatch. */
#include "qwnix.h"

static int slen(const char *s)
{
    int n = 0;
    while (s[n])
        n++;
    return n;
}

static int sequal(const char *a, const char *b, int n)
{
    for (int i = 0; i < n; i++)
        if (a[i] != b[i])
            return 0;
    return 1;
}

int main(int argc, char **argv)
{
    /* Idempotent across runs: start from no file. */
    sys_unlink("/tmp/probe.out");

    int fd = sys_open("/tmp/probe.out", O_WRONLY | O_CREAT);
    if (fd < 0)
        return 2;
    sys_write(fd, "probe-ok\n", 9);
    if (argc > 1) {
        sys_write(fd, "argv=", 5);
        sys_write(fd, argv[1], slen(argv[1]));
        sys_write(fd, "\n", 1);
    }
    sys_close(fd);

    /* Read the whole file back and verify what we wrote. */
    fd = sys_open("/tmp/probe.out", O_RDONLY);
    if (fd < 0)
        return 3;
    char buf[64];
    int n = sys_read(fd, buf, 63);
    sys_close(fd);

    int good = (n >= 9) && sequal(buf, "probe-ok\n", 9);
    if (argc > 1 && good) {
        /* "argv=<arg1>\n" must follow the first line */
        int alen = 5 + slen(argv[1]) + 1;
        good = (n >= 9 + alen) && sequal(buf + 9, "argv=", 5) &&
               sequal(buf + 14, argv[1], slen(argv[1])) &&
               buf[14 + slen(argv[1])] == '\n';
    }

    fd = sys_open("/tmp/probe.out", O_WRONLY | O_CREAT);
    if (fd < 0)
        return 4;
    sys_write(fd, good ? "read-ok\n" : "read-BAD\n", 8);
    sys_close(fd);

    sys_mkdir("/tmp/probedir");

    return good ? 0 : 5;
}