#ifndef DISK_H
#define DISK_H

#include "types.h"

/* Disk abstraction: Qwnix can read and write the boot disk through
 * two backends, selected automatically at boot time:
 *
 *   DISK_BIOS  BIOS int 13h disk services. Works for USB sticks and
 *              IDE/SATA disks when the machine boots in legacy
 *              (BIOS/CSM) mode - the same path the boot loader itself
 *              uses. Uses the drive number the BIOS handed to the
 *              boot loader, so a Qwnix that boots from a USB stick
 *              persists to that same stick.
 *   DISK_ATA   Direct programed I/O to the ISA ATA controller at
 *              0x1F0 (fallback for when BIOS services are
 *              unavailable, e.g. when booted with QEMU -kernel).
 *
 * All buffers passed to disk_read/disk_write must be at least
 * nsect*512 bytes and must not cross a 64 KiB boundary (a 16-byte
 * aligned buffer suffices; the filesystem uses 1024-aligned block
 * buffers, which never cross for reads of 1024 bytes or less).
 *
 * Low-memory communication area (see kernel/disk_bios.asm); the boot
 * loader stores the boot drive number at physical 0x500. */

#define DISK_BIOS  1
#define DISK_ATA   2

#define BIOS_BOOTDRV_ADDR  0x500u

int  disk_init(void);                       /* returns DISK_BIOS/DISK_ATA, or -1 */
int  disk_read(uint32_t lba, void *buf, uint32_t nsect);
int  disk_write(uint32_t lba, const void *buf, uint32_t nsect);
int  disk_backend(void);                    /* DISK_BIOS / DISK_ATA / 0 */
const char *disk_name(void);

#endif