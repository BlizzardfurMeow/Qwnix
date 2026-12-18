/* df - report filesystem space (via SYS_FSSTAT). */
#include "qwnix.h"
#include "ulib.h"

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    int st[4];
    if (sys_fsstat(st) != 0) {
        uerr("df", "", "fsstat failed");
        return 1;
    }

    int used = st[0], total = st[1];
    int iused = st[2], itotal = st[3];
    int pct = total ? (used * 100) / total : 0;
    char num[16];

    /* Lengths are computed with ulen(), not hand-counted: a wrong literal
     * length here overran/under-ran the write (NUL bytes leaked after the
     * header, the "(" after "blocks" was dropped, and the footer lost its
     * tail). ulen() keeps every write in sync with its string. */
    sys_write(1, "Filesystem / (ext2)\n", ulen("Filesystem / (ext2)\n"));
    sys_write(1, "     data: ", ulen("     data: "));
    sys_write(1, uitoa(used, num), ulen(num));
    sys_write(1, " / ", 3);
    sys_write(1, uitoa(total, num), ulen(num));
    sys_write(1, " KiB blocks (", ulen(" KiB blocks ("));
    sys_write(1, uitoa(pct, num), ulen(num));
    sys_write(1, "% used)\n", ulen("% used)\n"));
    sys_write(1, "   inodes: ", ulen("   inodes: "));
    sys_write(1, uitoa(iused, num), ulen(num));
    sys_write(1, " / ", 3);
    sys_write(1, uitoa(itotal, num), ulen(num));
    sys_write(1, "\n", 1);
    sys_write(1, "     disk: changes written through, survive reboot\n",
              ulen("     disk: changes written through, survive reboot\n"));
    return 0;
}