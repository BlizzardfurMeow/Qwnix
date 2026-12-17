#include "rtc.h"
#include "io.h"
#include "types.h"

#define CMOS_ADDR   0x70
#define CMOS_DATA   0x71

static uint8_t cmos(uint8_t reg)
{
    outb(CMOS_ADDR, reg);            /* bit 7 = 0: do not inhibit NMI */
    for (int i = 0; i < 16; i++)     /* small settle delay */
        io_pause();
    return inb(CMOS_DATA);
}

static int bcd(uint8_t v)
{
    return (int)(v >> 4) * 10 + (int)(v & 0x0F);
}

int rtc_read(int *year, int *month, int *day,
             int *hour, int *minute, int *second)
{
    /* Note: status register B bit 1 is the periodic-interrupt enable,
     * not an "RTC running" flag - emulators often leave it clear while
     * the clock keeps time, so it must not gate the read. Only the
     * update-in-progress bit (status A) matters. */
    uint8_t status_a = cmos(0x0A);
    int tries = 0;
    while ((status_a & 0x80) && tries < 100000) {   /* wait out the UIP bit */
        status_a = cmos(0x0A);
        tries++;
    }
    if (status_a & 0x80)
        return -1;

    *second = bcd(cmos(0x00));
    *minute = bcd(cmos(0x02));

    uint8_t h = cmos(0x04);
    if (h & 0x80)                    /* 12-hour mode, PM flag */
        *hour = ((int)(h & 0x7F) % 12) + 12;
    else
        *hour = (int)(h & 0x7F);

    *day = bcd(cmos(0x07));
    *month = bcd(cmos(0x08));

    /* The century register (0x32) is BCD on most firmwares and
     * emulators, but some store it in binary - accept either. */
    int c = cmos(0x32);
    int century = bcd((uint8_t)c);
    if (century < 19 || century > 99)
        century = (int)c;
    *year = (century ? century * 100 : 2000) + bcd(cmos(0x09));

    return 0;
}