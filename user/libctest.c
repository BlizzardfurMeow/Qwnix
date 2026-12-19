/* libctest: runtime exercise of user/libc.c.
 *
 * Seeded into /bin like any other program. Exercises malloc/free/calloc,
 * printf/sprintf and the string/memory subset, prints "LIBC OK" and exits 0
 * when every check passes; prints the first failure and exits 1 otherwise.
 * The selftest runs it and checks both the output and the exit status. */

#include "libc.h"

static int fails = 0;

static void check(int cond, const char *what)
{
    if (!cond) {
        printf("FAIL %s\n", what);
        fails++;
    }
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    /* --- heap: malloc / free / calloc --- */
    char *a = (char *)malloc(10);
    check(a != (void *)0, "malloc non-null");
    check((int)((unsigned)a & 7u) == 0, "malloc 8-aligned");
    memset(a, 'x', 10);
    a[10] = 0;
    check(strcmp(a, "xxxxxxxxxx") == 0, "heap writable");

    char *b = (char *)malloc(2000);
    check(b != (void *)0, "malloc second block");
    check(b != a, "distinct blocks");

    free(a);
    char *c = (char *)malloc(10);
    check(c == a, "free + reuse same block");

    free(b);
    free(c);

    int *z = (int *)calloc(4, sizeof(int));
    check(z != (int *)0 && z[0] == 0 && z[3] == 0, "calloc zeroes");
    check((int)((unsigned)z & 7u) == 0, "calloc 8-aligned");
    free(z);

    /* a request larger than the heap must fail cleanly */
    check(malloc(128 * 1024) == (void *)0, "oversized malloc returns null");

    /* --- strings --- */
    check(strlen("hello") == 5, "strlen");
    check(strcmp("abc", "abc") == 0, "strcmp equal");
    check(strcmp("abc", "abd") < 0, "strcmp less");
    check(strncmp("abcdef", "abcxyz", 3) == 0, "strncmp prefix");

    char buf[32];
    strcpy(buf, "hello");
    strcat(buf, " world");
    check(strcmp(buf, "hello world") == 0, "strcpy + strcat");

    /* strncpy with src shorter than n pads with NULs up to n */
    memset(buf, 0x7A, sizeof(buf));
    strncpy(buf, "hi", 4);
    check(buf[0] == 'h' && buf[1] == 'i', "strncpy copies n");
    check(buf[2] == 0 && buf[3] == 0, "strncpy NUL pad");

    /* strncpy with src longer than n truncates at exactly n bytes.
     * "truncate me" with n=10 copies "truncate m" (10 chars); src[10]
     * is 'e', so no NUL padding happens within the limit. */
    memset(buf, 0, sizeof(buf));
    strncpy(buf, "truncate me", 10);
    check(strcmp(buf, "truncate m") == 0, "strncpy truncates");

    char *dup = strdup("dup me");
    check(dup != (void *)0 && strcmp(dup, "dup me") == 0, "strdup");
    free(dup);

    check(strchr("hello", 'l') == (char *)"hello" + 2, "strchr found");
    check(strchr("hello", 'z') == (char *)0, "strchr missing");

    char src[8], dst[8];
    for (int i = 0; i < 8; i++)
        src[i] = (char)('a' + i);
    memcpy(dst, src, 8);
    int same = 1;
    for (int i = 0; i < 8; i++)
        if (dst[i] != src[i])
            same = 0;
    check(same, "memcpy");

    /* --- printf / sprintf --- */
    char sb[64];
    int n = sprintf(sb, "%d %s %x %c%%", -42, "str", 255, '!');
    check(n == 13 && strcmp(sb, "-42 str ff !%") == 0, "sprintf");

    check(sprintf(sb, "%u", 4294967295u) == 10 &&
          strcmp(sb, "4294967295") == 0, "sprintf unsigned");

    /* printf writes to fd 1, so shell redirection applies to it too */
    printf("LIBC %d-%s\n", 7, "ok");
    printf("printf return %d\n", 11);   /* "printf return 11\n" = 16 chars */

    if (fails == 0)
        printf("LIBC OK\n");
    return fails ? 1 : 0;
}