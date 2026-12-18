#ifndef PIPE_H
#define PIPE_H

#include "types.h"

/* Qwnix in-kernel pipes (cmd1 | cmd2 | ...).
 *
 * Each pipe is a fixed-capacity FIFO held in kernel memory. The shell runs
 * the stages of a pipeline sequentially: a producer segment fills its pipe,
 * then the consumer segment drains it. This replaces the old temp-file
 * bridge, so no filesystem node is touched and the data never leaves RAM.
 *
 * Note: this is buffer-and-forward. True interleaved streaming (producer and
 * consumer running concurrently, blocking on a full/empty pipe) would need a
 * scheduler; this cooperative kernel has none, so a producer that outruns the
 * buffer is truncated at PIPE_CAP. */

#define PIPE_CAP   16384    /* bytes buffered per pipe */
#define MAX_PIPES  4        /* simultaneous pipes -> up to 5-stage chains */

typedef struct {
    uint8_t buf[PIPE_CAP];
    int wpos;               /* bytes written so far */
    int rpos;               /* bytes consumed so far */
} pipe_t;

int  pipe_create(void);                             /* -> index, or -1 */
void pipe_reset(int idx);                           /* free for reuse */
int  pipe_write(int idx, const char *data, int len);/* -> bytes stored */
int  pipe_read(int idx, char *buf, int maxlen);     /* -> bytes read, 0 = EOF */
int  pipe_at_eof(int idx);                          /* 1 when drained */

#endif /* PIPE_H */