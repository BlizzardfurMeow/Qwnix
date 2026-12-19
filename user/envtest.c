/* envtest - read the environment variable QW_TEST (set by the shell's
 * `set` builtin) via syscall SYS_GETENV and print it. Prints
 * "value=<v>" when set, "missing" when not. The selftest sets/unsets
 * QW_TEST and checks this program's output through shell redirection. */
#include "qwnix.h"
#include "libc.h"

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    char buf[128];
    int rc = sys_getenv("QW_TEST", buf, (int)sizeof(buf));
    if (rc < 0) {
        printf("missing\n");
        return 0;
    }
    printf("value=%s\n", buf);
    return 0;
}