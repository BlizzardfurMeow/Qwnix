/* uname - print system name. */
#include "qwnix.h"

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    sys_write(1, "Qwnix 0.3 i686\n", 15);
    return 0;
}