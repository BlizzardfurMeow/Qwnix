/* Qwnix user C library (freestanding). Gives /bin programs the standard-C
 * names so they can be written idiomatically:
 *
 *   - heap:     a first-fit allocator over a static .bss array. There is no
 *               brk/mmap in the Qwnix ABI, so the heap is fixed per program
 *               and lives in that program's own address space (its task slot).
 *   - output:   printf / sprintf sharing one formatter; printf writes to fd 1
 *               (so redirection and pipes apply), sprintf writes to a buffer.
 *   - strings:  a string.h/memory.h subset under the standard names.
 *
 * Syscalls come from qwnix.h (int 0x81). The heap block header sits 8 bytes
 * before the returned pointer; all block sizes are multiples of 8 so every
 * returned pointer stays 8-byte aligned. */

#include "qwnix.h"
#include "libc.h"
#include <stdarg.h>

/* ------------------------------------------------------------------ */
/* heap: first-fit over a static array                                */
/* ------------------------------------------------------------------ */

#define HEAP_SIZE (64 * 1024)
static char heap[HEAP_SIZE] __attribute__((aligned(16)));

typedef struct blk {
    unsigned size;   /* data bytes (multiple of 8), excluding this header */
    unsigned used;   /* 1 = allocated, 0 = free */
} blk_t;

#define BLK_HDR ((int)sizeof(blk_t))   /* 8 */

static int heap_ready = 0;

void *malloc(int n)
{
    if (n <= 0)
        return (void *)0;
    if (!heap_ready) {
        /* .bss starts zeroed; turn the whole array into one free block. */
        blk_t *b = (blk_t *)heap;
        b->size = HEAP_SIZE - BLK_HDR;
        b->used = 0;
        heap_ready = 1;
    }

    unsigned need = ((unsigned)n + 7u) & ~7u;   /* round data up to 8 */
    char *p   = heap;
    char *end = heap + HEAP_SIZE;

    while (p + BLK_HDR + (int)need <= end) {
        blk_t *b = (blk_t *)p;
        if (!b->used && b->size >= need) {
            if (b->size >= need + (unsigned)BLK_HDR + 8u) {
                /* Split: the remainder becomes a new free block. */
                blk_t *rb = (blk_t *)(p + BLK_HDR + need);
                rb->size = b->size - need - (unsigned)BLK_HDR;
                rb->used = 0;
                b->size  = need;
            }
            b->used = 1;
            return p + BLK_HDR;
        }
        p += BLK_HDR + (int)b->size;
    }
    return (void *)0;   /* out of memory */
}

void free(void *ptr)
{
    if (!ptr || !heap_ready)
        return;
    char *p = (char *)ptr - BLK_HDR;
    if (p < heap || p >= heap + HEAP_SIZE)
        return;                       /* not a heap pointer: ignore */

    blk_t *b = (blk_t *)p;
    b->used = 0;

    /* Coalesce forward with an already-free neighbour. (Backward
     * coalescing would need the previous block's size; forward-only is
     * enough for the short-lived programs here.) */
    char *next = p + BLK_HDR + (int)b->size;
    if (next + BLK_HDR <= heap + HEAP_SIZE) {
        blk_t *nb = (blk_t *)next;
        if (!nb->used)
            b->size += (unsigned)BLK_HDR + nb->size;
    }
}

void *calloc(int n, int sz)
{
    int total = n * sz;
    char *p = (char *)malloc(total);
    if (p)
        for (int i = 0; i < total; i++)
            p[i] = 0;
    return p;
}

/* ------------------------------------------------------------------ */
/* formatted output                                                    */
/* ------------------------------------------------------------------ */

typedef struct {
    char *buf;   /* sprintf target (ignored when fd >= 0) */
    int   cap;   /* buffer capacity */
    int   len;   /* characters emitted so far */
    int   fd;    /* >= 0: emit to this fd instead of buf */
} out_t;

static void out_emit(out_t *o, const char *s, int n)
{
    if (o->fd >= 0) {
        sys_write(o->fd, s, n);
        o->len += n;
    } else if (o->len + n <= o->cap) {
        for (int i = 0; i < n; i++)
            o->buf[o->len + i] = s[i];
        o->len += n;
    }
}

static void out_char(out_t *o, char c)
{
    out_emit(o, &c, 1);
}

static void emit_uint(out_t *o, unsigned v, unsigned base)
{
    char tmp[12];
    int n = 0;
    if (v == 0)
        tmp[n++] = '0';
    while (v) {
        unsigned d = v % base;
        tmp[n++] = (char)(d < 10u ? '0' + d : 'a' + d - 10u);
        v /= base;
    }
    while (n)
        out_char(o, tmp[--n]);
}

static int vformat(out_t *o, const char *fmt, va_list ap)
{
    for (const char *f = fmt; *f; f++) {
        if (*f != '%') {
            out_char(o, *f);
            continue;
        }
        char c = *++f;
        if (!c)
            break;
        switch (c) {
        case 'd': {
            int v = va_arg(ap, int);
            if (v < 0) {
                out_char(o, '-');
                emit_uint(o, 0u - (unsigned)v, 10);  /* works for INT_MIN */
            } else {
                emit_uint(o, (unsigned)v, 10);
            }
            break;
        }
        case 'u':
            emit_uint(o, va_arg(ap, unsigned), 10);
            break;
        case 'x':
            emit_uint(o, va_arg(ap, unsigned), 16);
            break;
        case 'c':
            out_char(o, (char)va_arg(ap, int));
            break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            if (!s)
                s = "(null)";
            out_emit(o, s, strlen(s));
            break;
        }
        case '%':
            out_char(o, '%');
            break;
        default:
            out_char(o, '%');
            out_char(o, c);
            break;
        }
    }
    return o->len;
}

int sprintf(char *buf, const char *fmt, ...)
{
    out_t o;
    o.buf = buf;
    o.cap = 0x40000000;   /* effectively unbounded: caller sizes the buffer */
    o.len = 0;
    o.fd  = -1;
    va_list ap;
    va_start(ap, fmt);
    vformat(&o, fmt, ap);
    va_end(ap);
    buf[o.len] = 0;
    return o.len;
}

int printf(const char *fmt, ...)
{
    out_t o;
    o.buf = (char *)0;
    o.cap = 0;
    o.len = 0;
    o.fd  = 1;            /* stdout: redirection/pipes apply */
    va_list ap;
    va_start(ap, fmt);
    int n = vformat(&o, fmt, ap);
    va_end(ap);
    return n;
}

/* ------------------------------------------------------------------ */
/* string / memory                                                     */
/* ------------------------------------------------------------------ */

int strlen(const char *s)
{
    int n = 0;
    while (s[n])
        n++;
    return n;
}

char *strcpy(char *dst, const char *src)
{
    char *d = dst;
    while ((*d++ = *src++))
        ;
    return dst;
}

char *strncpy(char *dst, const char *src, int n)
{
    int copied = 0;
    while (copied < n && src[copied]) {
        dst[copied] = src[copied];
        copied++;
    }
    int pad = copied;
    while (pad < n) {
        dst[pad] = 0;
        pad++;
    }
    return dst;
}

int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

int strncmp(const char *a, const char *b, int n)
{
    for (int i = 0; i < n; i++) {
        if (a[i] != b[i])
            return (int)(unsigned char)a[i] - (int)(unsigned char)b[i];
        if (!a[i])
            break;
    }
    return 0;
}

char *strcat(char *dst, const char *src)
{
    char *d = dst + strlen(dst);
    while ((*d++ = *src++))
        ;
    return dst;
}

void *memcpy(void *dst, const void *src, int n)
{
    char *d = (char *)dst;
    const char *s = (const char *)src;
    for (int i = 0; i < n; i++)
        d[i] = s[i];
    return dst;
}

void *memset(void *dst, int c, int n)
{
    char *d = (char *)dst;
    for (int i = 0; i < n; i++)
        d[i] = (char)c;
    return dst;
}

char *strdup(const char *s)
{
    int n = strlen(s) + 1;
    char *p = (char *)malloc(n);
    if (p)
        for (int i = 0; i < n; i++)
            p[i] = s[i];
    return p;
}

char *strchr(const char *s, int c)
{
    char ch = (char)c;
    for (const char *p = s; ; p++) {
        if (*p == ch)
            return (char *)p;
        if (!*p)
            return (char *)0;
    }
}

char *strstr(const char *haystack, const char *needle)
{
    int nl = strlen(needle);
    if (!nl)
        return (char *)haystack;
    for (const char *p = haystack; *p; p++)
        if (strncmp(p, needle, nl) == 0)
            return (char *)p;
    return (char *)0;
}