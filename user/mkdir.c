/* mkdir - create directories. */
#include "qwnix.h"
#include "ulib.h"

int main(int argc, char **argv)
{
    if (argc < 2) {
        uerr("mkdir", "", "usage: mkdir DIR...");
        return 1;
    }

    int rc = 0;
    for (int i = 1; i < argc; i++) {
        if (sys_mkdir(argv[i]) != 0) {
            uerr("mkdir", argv[i], "cannot create");
            rc = 1;
        }
    }
    return rc;
}