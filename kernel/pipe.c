#include "pipe.h"

/* In-kernel FIFO pipes backing the shell's '|' operator. See pipe.h for the
 * buffer-and-forward model and its truncation caveat. */

static pipe_t pipes[MAX_PIPES];
static int pipe_used[MAX_PIPES];

int pipe_create(void)
{
    for (int i = 0; i < MAX_PIPES; i++) {
        if (!pipe_used[i]) {
            pipe_used[i] = 1;
            pipes[i].wpos = 0;
            pipes[i].rpos = 0;
            return i;
        }
    }
    return -1;   /* no free pipe slot */
}

void pipe_reset(int idx)
{
    if (idx < 0 || idx >= MAX_PIPES)
        return;
    pipe_used[idx] = 0;
    pipes[idx].wpos = 0;
    pipes[idx].rpos = 0;
}

int pipe_write(int idx, const char *data, int len)
{
    if (idx < 0 || idx >= MAX_PIPES || len <= 0)
        return 0;
    pipe_t *p = &pipes[idx];
    int space = PIPE_CAP - p->wpos;
    if (space <= 0)
        return 0;              /* buffer full; no reader interleaves to free it */
    if (len > space)
        len = space;
    for (int i = 0; i < len; i++)
        p->buf[p->wpos + i] = (uint8_t)data[i];
    p->wpos += len;
    return len;
}

int pipe_read(int idx, char *buf, int maxlen)
{
    if (idx < 0 || idx >= MAX_PIPES || maxlen <= 0)
        return 0;
    pipe_t *p = &pipes[idx];
    int avail = p->wpos - p->rpos;
    if (avail <= 0)
        return 0;              /* drained: EOF */
    if (maxlen > avail)
        maxlen = avail;
    for (int i = 0; i < maxlen; i++)
        buf[i] = (char)p->buf[p->rpos + i];
    p->rpos += maxlen;
    return maxlen;
}

int pipe_at_eof(int idx)
{
    if (idx < 0 || idx >= MAX_PIPES)
        return 1;
    return pipes[idx].rpos >= pipes[idx].wpos;
}