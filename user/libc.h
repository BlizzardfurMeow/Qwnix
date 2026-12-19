#ifndef LIBC_H
#define LIBC_H

/* A small C library for Qwnix user programs (freestanding - no host libc).
 * Implemented in user/libc.c and linked into every /bin program by
 * build.bat, so programs can be written with the standard-C names.
 *
 * Provides:
 *   - a first-fit heap:      malloc / free / calloc
 *   - formatted output:      printf / sprintf  (%d %u %x %c %s %%)
 *   - string/memory subset:  strlen strcpy strncpy strcmp strncmp strcat
 *                            memcpy memset strdup strchr
 *
 * Syscalls (int 0x81) come from qwnix.h. printf writes to fd 1, so shell
 * redirection ("> file", pipes) applies to it like any other stdout write.
 */

#include "qwnix.h"

/* --- heap (static .bss array in each program's address space) --- */
void  *malloc(int n);
void   free(void *p);
void  *calloc(int n, int sz);

/* --- formatted output --- */
int printf(const char *fmt, ...);
int sprintf(char *buf, const char *fmt, ...);

/* --- string / memory (standard names) --- */
int   strlen(const char *s);
char *strcpy(char *dst, const char *src);
char *strncpy(char *dst, const char *src, int n);
int   strcmp(const char *a, const char *b);
int   strncmp(const char *a, const char *b, int n);
char *strcat(char *dst, const char *src);
void *memcpy(void *dst, const void *src, int n);
void *memset(void *dst, int c, int n);
char *strdup(const char *s);          /* malloc'd copy; NULL if out of memory */
char *strchr(const char *s, int c);
char *strstr(const char *haystack, const char *needle);  /* substring search */

#endif /* LIBC_H */