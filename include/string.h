#ifndef STRING_H
#define STRING_H

/* Minimal freestanding string/memory functions.
 * These replace libc's versions; the kernel links with -nostdlib. */

int   strlen(const char *s);
char *strcpy(char *dst, const char *src);
char *strncpy(char *dst, const char *src, int n);
int   strcmp(const char *a, const char *b);
int   strncmp(const char *a, const char *b, int n);
char *strcat(char *dst, const char *src);
char *strchr(const char *s, int c);
char *strrchr(const char *s, int c);
char *strstr(const char *haystack, const char *needle);

void *memcpy(void *dst, const void *src, int n);
void *memmove(void *dst, const void *src, int n);
void *memset(void *dst, int c, int n);
int   memcmp(const void *a, const void *b, int n);

#endif /* STRING_H */