#ifndef IO_H
#define IO_H

#include "types.h"

/* x86 port I/O */
static inline uint8_t inb(uint16_t port)
{
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint16_t inw(uint16_t port)
{
    uint16_t value;
    __asm__ volatile ("inw %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static inline void outw(uint16_t port, uint16_t value)
{
    __asm__ volatile ("outw %0, %1" : : "a"(value), "Nd"(port));
}

static inline void io_pause(void)
{
    /* plain nop: the `pause` instruction is 586+, and QEMU's default
     * i386 CPU is a 486 */
    __asm__ volatile ("nop");
}

static inline void khalt(void)
{
    __asm__ volatile ("cli; hlt");
}

#endif /* IO_H */