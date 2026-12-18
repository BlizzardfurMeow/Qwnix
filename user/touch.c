/* touch - create empty files (existing files keep their contents). */
#include "qwnix.h"
#include "ulib.h"

int main(int argc, char **argv)
{
    if (argc < 2) {
        uerr("touch", "", "usage: touch FILE...");
        return 1;
    }

    int rc = 0;
    for (int i = 1; i < argc; i++) {
        int fd = sys_open(argv[i], O_WRONLY | O_CREAT);
        if (fd < 0) {
            uerr("touch", argv[i], "cannot create");
            rc = 1;
        } else {
            sys_close(fd);
        }
    }
    return rc;
}