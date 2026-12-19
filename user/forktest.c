/* forktest - fork/wait diagnostic for the selftest (process model).
 *
 * Sets a marker to 1, then forks. The child inherits the marker,
 * changes its private copy to 2, writes "child 2\n" to /tmp/fk_child.txt
 * and exits with status 7. The parent blocks in wait(), records the
 * status it got ("7"), verifies its own marker is still 1 (the child's
 * change stayed private), and confirms that waiting on a pid that never
 * existed fails with ECHILD.
 *
 * Output files (all in /tmp): fk_child.txt, fk_status.txt,
 * fk_parent.txt, fk_echild.txt. Exits 0 when everything held, 1 on a
 * failed fork or wait. */
#include "qwnix.h"
#include "ulib.h"

static int marker = 1;

/* Write s (n bytes) to path, replacing any previous content. */
static void put(const char *path, const char *s, int n)
{
    sys_unlink(path);              /* ignore ENOENT */
    int f = sys_open(path, O_WRONLY | O_CREAT);
    if (f < 0)
        return;
    sys_write(f, s, n);
    sys_close(f);
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    int pid = sys_fork();
    if (pid < 0) {
        uerr("forktest", "", uerrmsg(pid));
        put("/tmp/fk_parent.txt", "fork FAIL\n", 10);
        return 1;
    }

    if (pid == 0) {
        /* Child: inherited marker == 1; this change is private. */
        marker = 2;
        char b[16];
        int n = 0;
        const char *pre = "child ";
        for (int i = 0; pre[i]; i++)
            b[n++] = pre[i];
        uitoa(marker, b + n);
        n += ulen(b + n);
        b[n++] = '\n';
        put("/tmp/fk_child.txt", b, n);
        sys_exit(7);
    }

    /* Parent: block until the child finishes. */
    int st = sys_wait(pid);
    if (st < 0) {
        uerr("forktest", "", uerrmsg(st));
        put("/tmp/fk_status.txt", "wait FAIL\n", 10);
        return 1;
    }
    char b[16];
    uitoa(st, b);
    put("/tmp/fk_status.txt", b, ulen(b));

    if (marker == 1)
        put("/tmp/fk_parent.txt", "parent 1\n", 9);
    else
        put("/tmp/fk_parent.txt", "parent BAD\n", 11);

    if (sys_wait(4242) == -ECHILD)
        put("/tmp/fk_echild.txt", "echild ok\n", 10);
    else
        put("/tmp/fk_echild.txt", "echild BAD\n", 11);

    return 0;
}