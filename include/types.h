#ifndef TYPES_H
#define TYPES_H

/* Freestanding type definitions - no libc available */
typedef unsigned char      uint8_t;
typedef unsigned short     uint16_t;
typedef unsigned int       uint32_t;
typedef signed char        int8_t;
typedef short              int16_t;
typedef int                int32_t;

typedef unsigned int       uintptr_t;

#define NULL ((void *)0)
#define True  1
#define False 0

#endif /* TYPES_H */