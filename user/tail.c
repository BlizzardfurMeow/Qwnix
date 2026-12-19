/* tail - print the last N lines of a file (default 10).
 * Usage: tail [-n N] FILE   or   tail -N FILE
 *
 * Implementation: accumulate lines into a fixed array of up to 10 slots;
 * once full, overwrite the oldest slot cyclically. At EOF the held lines
 * are printed oldest-first. This matches the builtin tail (last N lines).
 */
#include "qwnix.h"
#include "libc.h"
#include "ulib.h"

#define MAXLINE 256
#define MAXSLOTS 10

static char slot_buf[MAXSLOTS][MAXLINE + 1];
static int  slot_len[MAXSLOTS];

static int parse_count(int argc, char **argv, int *out_idx)
{
    int count = 10;
    int i = 1;
    if (i < argc && argv[i][0] == '-') {
        if (!strncmp(argv[i], "-n", 2)) {
            i++;
            if (i < argc) {
                const char *p = argv[i];
                int v = 0;
                if (*p >= '0' && *p <= '9') {
                    while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
                    count = v;
                }
                i++;
            }
        } else {
            const char *p = argv[i] + 1;
            int v = 0;
            if (*p >= '0' && *p <= '9') {
                while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
                count = v;
            }
            i++;
        }
    }
    if (count <= 0) count = 10;
    if (count > MAXSLOTS) count = MAXSLOTS;
    *out_idx = i;
    return count;
}

int main(int argc, char **argv)
{
    int idx;
    int count = parse_count(argc, argv, &idx);
    if (idx >= argc) {
        uerr("tail", "", "usage: tail [-n N] FILE");
        return 1;
    }

    int fd = sys_open(argv[idx], O_RDONLY);
    if (fd < 0) {
        uerr("tail", argv[idx], uerrmsg(fd));
        return 1;
    }

    static char buf[4096];
    int filled = 0;   /* number of slots currently holding data */
    int next = 0;     /* slot index for the next completed line */
    int cur_len = 0;  /* length of the line currently being built */
    int rc = 0;
    int n;

    while ((n = sys_read(fd, buf, (int)sizeof(buf))) > 0) {
        for (int j = 0; j < n; j++) {
            char c = buf[j];
            if (c == '\n') {
                slot_buf[next][cur_len] = 0;
                slot_len[next] = cur_len;
                if (filled < count) filled++;
                cur_len = 0;
                next = (next + 1) % count;
            } else if (cur_len < MAXLINE) {
                slot_buf[next][cur_len++] = c;
            }
        }
    }

    /* Flush a final line that had no trailing newline. */
    if (cur_len > 0) {
        slot_buf[next][cur_len] = 0;
        slot_len[next] = cur_len;
        if (filled < count) filled++;
        cur_len = 0;
        next = (next + 1) % count;
    }

    if (n < 0) {
        uerr("tail", argv[idx], "read error");
        rc = 1;
    }
    sys_close(fd);

    /* Determine the oldest held slot.
     * - Not full yet: slots 0..filled-1 in order.
     * - Full: the oldest is the slot just past `next` (about to be overwritten). */
    if (filled < count) {
        for (int s = 0; s < filled; s++) {
            if (slot_len[s] > 0) {
                sys_write(1, slot_buf[s], slot_len[s]);
                sys_write(1, "\n", 1);
            }
        }
    } else {
        int start = next; /* oldest when ring is full */
        for (int s = 0; s < count; s++) {
            int slot = (start + s) % count;
            if (slot_len[slot] > 0) {
                sys_write(1, slot_buf[slot], slot_len[slot]);
                sys_write(1, "\n", 1);
            }
        }
    }
    return rc;
}