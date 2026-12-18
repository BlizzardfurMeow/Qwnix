#ifndef USERSPACE_H
#define USERSPACE_H

#include "types.h"

/* Userspace programs embedded in the kernel image (kernel/userblobs.asm
 * assembles the ELF files built from the user directory into it).
 * fs_format() seeds them into /bin so the shell can run them as ELF32
 * ring-3 programs.
 *
 * Sizes are runtime values: the difference of two extern symbols is not
 * a compile-time constant in C (unlike in nasm), so the table stores
 * the start/end pointers and sizes are computed on demand. */

struct user_blob {
    const char    *name;    /* file name in /bin */
    const uint8_t *start;   /* ELF image */
    const uint8_t *end;     /* one past the last byte */
};

int  user_blob_count(void);
const struct user_blob *user_blob_get(int i);
uint32_t user_blob_size(int i);

/* Create every embedded program as a file in directory `dir`. */
void user_seed_bin(int dir);

#endif /* USERSPACE_H */