/* rmdir - remove empty directories. */
#include "qwnix.h"
#include "ulib.h"

int main(int argc, char **argv)
{
    if (argc < 2) {
        uerr("rmdir", "", "usage: rmdir DIR...");
        return 1;
    }

    int rc = 0;
    for (int i = 1; i < argc; i++) {
        if (sys_rmdir(argv[i]) != 0) {
            uerr("rmdir", argv[i], "Directory not empty or not a directory");
            rc = 1;
        }
    }
    return rc;
}