/* hello - the smallest possible Qwnix userspace program: one write to
 * stdout (fd 1), exit 0. Proves the full ring-3 path end to end:
 * shell -> ELF loader -> iret -> int 0x81 -> SYS_EXIT. */
#include "qwnix.h"

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    sys_write(1, "Hello from ring 3!\n", 19);
    return 0;
}