/* rm - remove files. */
#include "qwnix.h"
#include "ulib.h"

int main(int argc, char **argv)
{
    if (argc < 2) {
        uerr("rm", "", "usage: rm FILE...");
        return 1;
    }

    int rc = 0;
    for (int i = 1; i < argc; i++) {
        if (sys_unlink(argv[i]) != 0) {
            uerr("rm", argv[i], "No such file or directory");
            rc = 1;
        }
    }
    return rc;
}