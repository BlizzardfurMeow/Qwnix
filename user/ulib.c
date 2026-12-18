#include "qwnix.h"
#include "ulib.h"

int ulen(const char *s)
{
    int n = 0;
    while (s[n])
        n++;
    return n;
}

int ucmp(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

int ucmpn(const char *a, const char *b, int n)
{
    for (int i = 0; i < n; i++) {
        if (a[i] != b[i])
            return (int)(unsigned char)a[i] - (int)(unsigned char)b[i];
        if (!a[i])
            break;
    }
    return 0;
}

char *ustr(const char *haystack, const char *needle)
{
    int nl = ulen(needle);
    if (!nl)
        return (char *)haystack;
    for (const char *p = haystack; *p; p++)
        if (ucmpn(p, needle, nl) == 0)
            return (char *)p;
    return (char *)0;
}

char *uitoa(int v, char *buf)
{
    char tmp[16];
    int n = 0;
    int neg = 0;

    if (v < 0) {
        neg = 1;
        v = -v;
    }
    if (v == 0)
        tmp[n++] = '0';
    while (v && n < 15) {
        tmp[n++] = (char)('0' + v % 10);
        v /= 10;
    }

    int i = 0;
    if (neg)
        buf[i++] = '-';
    while (n > 0)
        buf[i++] = tmp[--n];
    buf[i] = 0;
    return buf;
}

void *ucopy(void *dst, const void *src, int n)
{
    char *d = (char *)dst;
    const char *s = (const char *)src;
    for (int i = 0; i < n; i++)
        d[i] = s[i];
    return dst;
}

const char *ubasename(const char *path)
{
    const char *slash = (const char *)0;
    for (const char *p = path; *p; p++)
        if (*p == '/')
            slash = p;
    return slash ? slash + 1 : path;
}

void uerr(const char *tool, const char *arg, const char *msg)
{
    sys_write(2, tool, ulen(tool));
    sys_write(2, ": ", 2);
    if (arg && arg[0]) {
        sys_write(2, arg, ulen(arg));
        sys_write(2, ": ", 2);
    }
    sys_write(2, msg, ulen(msg));
    sys_write(2, "\n", 1);
}

const char *uerrmsg(int rc)
{
    switch (rc) {
    case -EPERM:   return "Permission denied";
    case -ENOENT:  return "No such file or directory";
    case -EISDIR:  return "Is a directory";
    case -ENOTDIR: return "Not a directory";
    case -ENFILE:  return "Too many files";
    default:       return "Input/output error";
    }
}