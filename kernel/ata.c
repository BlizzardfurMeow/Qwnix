#include "ata.h"
#include "io.h"
#include "types.h"

#define ATA_DATA    0x1F0
#define ATA_ERR     0x1F1     /* error/features register */
#define ATA_SECT    0x1F2     /* sector count */
#define ATA_LBA0    0x1F3
#define ATA_LBA1    0x1F4
#define ATA_LBA2    0x1F5
#define ATA_DRIVE   0x1F6     /* drive/head select */
#define ATA_CMD     0x1F7     /* command (read = status) */
#define ATA_CTRL    0x3F6     /* alternate status */

#define STA_BSY     0x80
#define STA_DRQ     0x08
#define STA_ERR     0x04

#define CMD_READ    0x20
#define CMD_WRITE   0x30
#define CMD_FLUSH   0xE7
#define CMD_IDENT   0xEC

/* Master drive, LBA mode: bit 7 = drive select, bit 6 = LBA mode
 * (0xA0 would be CHS mode - the controller would reinterpret the
 * registers as cylinder/head/sector and alias our LBAs elsewhere).
 * LBA bits 24-27 go in the low nibble. */
#define SEL_MASTER  0xE0

#define TIMEOUT     300000

static uint8_t ata_status(void)
{
    return inb(ATA_CMD);      /* reading the command register gives status */
}

/* Wait until the drive raises DRQ (or fails). Returns 0 or -1. */
static int ata_wait_drq(void)
{
    for (int i = 0; i < TIMEOUT; i++) {
        uint8_t s = ata_status();
        if (s & STA_ERR)
            return -1;
        if (s & STA_DRQ)
            return 0;
        io_pause();
    }
    return -1;
}

/* Wait until the drive is no longer busy. Returns 0 or -1. */
static int ata_wait_bsy_clear(void)
{
    for (int i = 0; i < TIMEOUT; i++) {
        if (!(ata_status() & STA_BSY))
            return 0;
        io_pause();
    }
    return -1;
}

static void ata_select(uint32_t lba, uint8_t count)
{
    outb(ATA_ERR, 0);                          /* features: none */
    outb(ATA_SECT, count);
    outb(ATA_LBA0, (uint8_t)(lba & 0xFF));
    outb(ATA_LBA1, (uint8_t)((lba >> 8) & 0xFF));
    outb(ATA_LBA2, (uint8_t)((lba >> 16) & 0xFF));
    outb(ATA_DRIVE, (uint8_t)(SEL_MASTER | ((lba >> 24) & 0x0F)));
}

int ata_read(uint32_t lba, void *buf, uint32_t nsect)
{
    uint16_t *p = (uint16_t *)buf;

    while (nsect--) {
        if (ata_wait_bsy_clear() < 0)
            return -1;
        ata_select(lba, 1);
        outb(ATA_CMD, CMD_READ);
        if (ata_wait_drq() < 0)
            return -1;
        for (int i = 0; i < 256; i++)
            p[i] = inw(ATA_DATA);
        p += 256;                /* next sector lands in the next 512 bytes */
        lba++;
    }
    return 0;
}

int ata_write(uint32_t lba, const void *buf, uint32_t nsect)
{
    const uint16_t *p = (const uint16_t *)buf;

    while (nsect--) {
        if (ata_wait_bsy_clear() < 0)
            return -1;
        ata_select(lba, 1);
        outb(ATA_CMD, CMD_WRITE);
        if (ata_wait_drq() < 0)
            return -1;
        for (int i = 0; i < 256; i++)
            outw(ATA_DATA, p[i]);
        p += 256;                /* source advances with the sector */
        lba++;
    }

    /* Flush the drive's cache so data really hits the image file */
    outb(ATA_CMD, CMD_FLUSH);
    return ata_wait_bsy_clear();
}

int ata_probe(void)
{
    /* IDENTIFY DEVICE: select the master drive (0xA0 = drive select
     * without the LBA bit; bit 4 = 0 selects master) and issue the
     * command. A nonexistent device leaves the status register at
     * 0xFF (no bit set); a real drive fills word 0 with a nonzero
     * serial-number value. */
    outb(ATA_ERR, 0);
    outb(ATA_SECT, 0);
    outb(ATA_LBA0, 0);
    outb(ATA_LBA1, 0);
    outb(ATA_LBA2, 0);
    outb(ATA_DRIVE, 0xA0);
    io_pause();
    outb(ATA_CMD, CMD_IDENT);

    for (int i = 0; i < TIMEOUT; i++) {
        uint8_t s = ata_status();
        if (s == 0xFF)
            return -1;                    /* no device on this port */
        if (!(s & STA_BSY)) {
            if (s & STA_DRQ) {
                uint16_t w0 = inw(ATA_DATA);
                uint16_t w1 = inw(ATA_DATA);
                (void)w1;
                if (w0 == 0 || w0 == 0xFFFF)
                    return -1;            /* no drive behind the port */
                /* Drain the rest of the IDENTIFY sector: leaving DRQ
                 * pending with 254 words queued poisons the next
                 * command (its data phase collides with the stale
                 * FIFO, writes vanish, reads return garbage). */
                for (int d = 0; d < 512; d++) {
                    if (!(ata_status() & STA_DRQ))
                        break;
                    (void)inw(ATA_DATA);
                }
                return 0;
            }
            if (s & STA_ERR)
                return -1;
        }
        io_pause();
    }
    return -1;
}