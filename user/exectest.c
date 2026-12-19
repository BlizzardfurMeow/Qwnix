/* exectest - exec test for the selftest (process model).
 *
 * Forks; the child execs itself with argv {"exectest", "child"}. The
 * exec'd program sees argc==2 and argv[1]=="child", writes a marker
 * file, and exits 0. The parent's wait() receives that status. The
 * parent verifies its own argc is still 1 (exec never ran in the
 * parent) via /tmp/ex_parent.txt.
 *
 * Output files (all in /tmp): ex_child.txt, ex_status.txt,
 * ex_parent.txt. Exits 0 when everything held, 1 on a failed fork,
 * exec or wait. */
#include "qwnix.h"
#include "ulib.h"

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
    if (argc == 2 && ustr(argv[1], "child")) {
        /* exec'd child */
        put("/tmp/ex_child.txt", "ok\n", 3);
        sys_exit(0);
    }

    /* Original parent. */
    int pid = sys_fork();
    if (pid < 0) {
        uerr("exectest", "", uerrmsg(pid));
        return 1;
    }

    if (pid == 0) {
        char *args[3];
        args[0] = "exectest";
        args[1] = "child";
        args[2] = 0;
        int rc = sys_exec("/bin/exectest", args);
        /* Only reached if exec failed - report which errno, then die. */
        uerr("exectest", "exec", uerrmsg(rc));
        sys_exit(1);
    }

    int st = sys_wait(pid);
    if (st < 0) {
        uerr("exectest", "", uerrmsg(st));
        return 1;
    }

    char b[16];
    uitoa(st, b);
    put("/tmp/ex_status.txt", b, ulen(b));

    /* argv[0] is the full path the shell passed, so argc==1 proves the
     * parent never exec'd. */
    sys_unlink("/tmp/ex_parent.txt");
    int pf = sys_open("/tmp/ex_parent.txt", O_WRONLY | O_CREAT);
    if (pf >= 0) {
        sys_write(pf, "parent ", 7);
        sys_write(pf, argc == 1 ? "1\n" : "BAD\n", argc == 1 ? 2 : 4);
        sys_close(pf);
    }

    return 0;
}