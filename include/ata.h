#ifndef ATA_H
#define ATA_H

#include "types.h"

/* Programmed-I/O driver for the standard ISA ATA hard disk
 * (primary controller, master drive - QEMU's -hda).
 *
 * Both functions transfer whole 512-byte sectors and return
 * 0 on success or -1 on timeout / disk error. */

int ata_read(uint32_t lba, void *buf, uint32_t nsect);
int ata_write(uint32_t lba, const void *buf, uint32_t nsect);

/* Returns >= 0 when an ATA drive is present on the primary
 * controller's master port (IDENTIFY word 0 is valid), or -1 when
 * there is no device / no drive. Used to decide whether the ATA
 * fallback backend is safe to select. */
int ata_probe(void);

#endif /* ATA_H */