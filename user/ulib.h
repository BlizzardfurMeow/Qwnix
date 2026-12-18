#ifndef ULIB_H
#define ULIB_H

/* Shared helpers for the /bin tool programs (freestanding - no libc).
 * Implemented in user/ulib.c, linked into every tool. */

int   ulen(const char *s);
int   ucmp(const char *a, const char *b);
int   ucmpn(const char *a, const char *b, int n);
char *ustr(const char *haystack, const char *needle); /* substring, NULL if absent */
char *uitoa(int v, char *buf);       /* decimal into buf, returns buf */
void *ucopy(void *dst, const void *src, int n);
const char *ubasename(const char *path);  /* pointer into path */

/* stderr helper: "tool: arg: msg\n" (empty arg omits "arg: ") */
void uerr(const char *tool, const char *arg, const char *msg);

/* Map a negative syscall return (-errno) to a human message, e.g.
 * "Permission denied". Used so tools report EPERM distinctly from
 * ENOENT instead of hardcoding one string. */
const char *uerrmsg(int rc);

#endif /* ULIB_H */