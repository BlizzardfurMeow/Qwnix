/* ls - list directory contents.
 *
 * Matches the builtin's layout: column-major grid, colw = maxlen + 2,
 * 80-column terminal width, directories get a trailing "/", files print
 * their basename, empty dirs print "(empty)".
 *
 * sys_readdir returns [type byte][name][NUL], so the directory flag is
 * known without any extra stat() per child. */
#include "qwnix.h"
#include "ulib.h"

#define MAX_CHILDREN 64
#define NAME_MAX_LOCAL 48

static char names[MAX_CHILDREN][NAME_MAX_LOCAL];
static int  isdir[MAX_CHILDREN];

int main(int argc, char **argv)
{
    const char *path = (argc > 1) ? argv[1] : ".";

    stat_t st;
    if (sys_stat(path, &st) != 0) {
        uerr("ls", path, "No such file or directory");
        return 1;
    }

    if (st.type == FS_TYPE_FILE) {
        sys_write(1, ubasename(path), ulen(ubasename(path)));
        sys_write(1, "\n", 1);
        return 0;
    }

    int fd = sys_opendir(path);
    if (fd < 0) {
        uerr("ls", path, "Cannot open directory");
        return 1;
    }

    int count = 0;
    int n;
    while (count < MAX_CHILDREN &&
           (n = sys_readdir(fd, names[count], NAME_MAX_LOCAL)) > 0) {
        isdir[count] = ((unsigned char)names[count][0] == FS_TYPE_DIR);
        /* Shift the name down past the type byte. */
        int nn = n - 1;
        for (int j = 0; j < nn; j++)
            names[count][j] = names[count][j + 1];
        names[count][nn] = 0;
        count++;
    }
    sys_close(fd);

    if (count == 0) {
        sys_write(1, "(empty)\n", 7);
        return 0;
    }

    /* Column layout, like the builtin. */
    int maxlen = 0;
    for (int i = 0; i < count; i++) {
        int len = ulen(names[i]) + (isdir[i] ? 1 : 0);
        if (len > maxlen)
            maxlen = len;
    }

    int colw = maxlen + 2;
    int cols = 80 / colw;
    if (cols < 1)
        cols = 1;
    int rows = (count + cols - 1) / cols;

    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            int idx = c * rows + r;
            if (idx >= count)
                continue;
            sys_write(1, names[idx], ulen(names[idx]));
            if (isdir[idx])
                sys_write(1, "/", 1);
            int nlen = ulen(names[idx]) + (isdir[idx] ? 1 : 0);
            for (int p = nlen; p < colw; p++)
                sys_write(1, " ", 1);
        }
        sys_write(1, "\n", 1);
    }
    return 0;
}