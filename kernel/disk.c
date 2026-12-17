#include "disk.h"
#include "ata.h"
#include "console.h"
#include "string.h"
#include "types.h"

/* Trampoline (kernel/disk_bios.asm) */
extern void disk_bios_call(void);
extern uint8_t stub16_start[];
extern uint8_t stub16_end[];

/* Low-memory communication area (see disk_bios.asm) */
#define BOOTDRV_ADDR  0x500u
#define VECTOR_ADDR   0x501u   /* int vector the 16-bit stub should use */
#define BOX_IN        0x510u
/* Results are judged by the returned registers, not the captured
 * flags: the stub's pushf/pop flag save is unreliable under some
 * decode modes (it reads a constant 0x0093 even on successful calls). */
#define RES_AX        0x520u
#define RES_DX        0x524u
#define RES_CX        0x526u
#define RES_BX        0x528u
#define DAP_ADDR      0x530u
#define STUB_ADDR     0x6000u
/* CHS transfers address their buffer through ES:BX, which cannot reach
 * above 64 KiB. The CHS paths bounce each sector through this 512-byte
 * scratch area instead (free conventional memory, below the stub). */
#define BOUNCE_ADDR   0x5800u

#define STUB_COPY_SIZE  ((uint32_t)(stub16_end - stub16_start))

#define REG16(addr)  (*(volatile uint16_t *)(unsigned long)(addr))

static int backend;           /* 0 = none, DISK_BIOS, or DISK_ATA */
static uint8_t bios_drive;    /* drive number the BIOS booted us from */
static int edd;               /* BIOS extended disk services (EDD) present */

/* Probe buffer for the disk_init() detection read: 1024-aligned so a
 * 512-byte read can never cross a 64 KiB boundary. */
static uint8_t probe_buf[1024] __attribute__((aligned(1024)));

/* Run one BIOS interrupt service through the trampoline. `vec` is the
 * interrupt vector (0x13 for the disk services, 0x15 for EDD); the
 * 16-bit stub reads it from 0x501. All registers are passed by value;
 * the BIOS clobbers everything. */
static void bios_call_vec(uint16_t vec, uint16_t ax, uint16_t bx,
                          uint16_t cx, uint16_t dx,
                          uint16_t si, uint16_t di, uint16_t bp)
{
    *(volatile uint8_t *)(unsigned long)VECTOR_ADDR = (uint8_t)vec;
    uint16_t *box = (uint16_t *)(unsigned long)BOX_IN;
    box[0] = ax;
    box[1] = bx;
    box[2] = cx;
    box[3] = dx;
    box[4] = si;
    box[5] = di;
    box[6] = bp;
    disk_bios_call();
}

static void bios_call(uint16_t ax, uint16_t bx, uint16_t cx, uint16_t dx,
                      uint16_t si, uint16_t di, uint16_t bp)
{
    bios_call_vec(0x13, ax, bx, cx, dx, si, di, bp);
}

/* LBA -> cylinder/head/sector conversion shared by the CHS paths.
 * The BIOS geometry (int 13h AH=08h) gives the physical sector count
 * per cylinder and head count. Returns 0, or -1 when the LBA does not
 * fit the geometry. */
struct chs {
    uint16_t cyl;
    uint16_t head;
    uint16_t sector;      /* 1-based */
};

static int lba_to_chs(uint32_t lba, uint16_t heads, uint16_t secs,
                      struct chs *out)
{
    if (heads == 0 || secs == 0)
        return -1;
    uint32_t hbs = (uint32_t)heads * secs;
    uint32_t cyl = lba / hbs;
    uint32_t rem = lba % hbs;
    if (cyl > 1023)
        return -1;
    out->cyl = (uint16_t)cyl;
    out->head = (uint16_t)(rem / secs);
    out->sector = (uint16_t)(rem % secs + 1);
    return 0;
}

/* int 13h AH=08h: BIOS drive geometry (heads, sectors per track).
 * The trampoline's flag capture is unreliable (constant 0x0093 even
 * on successful calls), so success is judged by the returned registers:
 * AX = 0x0000. DH gives the max head number, CL bits 0-5 the sectors
 * per track. */
static int bios_geometry(uint16_t *heads, uint16_t *secs)
{
    bios_call(0x0800, 0, 0, bios_drive, 0, 0, 0);
    if (REG16(RES_AX) != 0)
        return -1;
    *heads = ((REG16(RES_DX) >> 8) & 0xFF) + 1;  /* DH = max head no. */
    *secs = REG16(RES_CX) & 0x3F;            /* CL bits 0-5 = sectors */
    if (*heads == 0 || *secs == 0)
        return -1;
    return 0;
}

/* Fill the Disk Address Packet at DAP_ADDR for an LBA-based transfer
 * of `nsect` sectors between the disk and the buffer at physical
 * address `phys`. The buffer must not cross a 64 KiB boundary (the
 * BIOS works in real mode), so callers keep block buffers 1024-byte
 * aligned. */
static void dap_fill(uint32_t lba, uint32_t phys, uint32_t nsect)
{
    uint8_t *dap = (uint8_t *)(unsigned long)DAP_ADDR;

    dap[0] = 0x10;                       /* packet size */
    dap[1] = 0;                          /* reserved */
    dap[2] = (uint8_t)(nsect & 0xFF);
    dap[3] = (uint8_t)((nsect >> 8) & 0xFF);
    uint16_t seg = (uint16_t)(phys >> 4);
    uint16_t off = (uint16_t)(phys & 0xF);
    dap[4] = (uint8_t)(off & 0xFF);       /* buffer segment:offset */
    dap[5] = (uint8_t)(off >> 8);
    dap[6] = (uint8_t)(seg & 0xFF);
    dap[7] = (uint8_t)(seg >> 8);
    dap[8]  = (uint8_t)(lba & 0xFF);
    dap[9]  = (uint8_t)((lba >> 8) & 0xFF);
    dap[10] = (uint8_t)((lba >> 16) & 0xFF);
    dap[11] = (uint8_t)((lba >> 24) & 0xFF);
}

/* int 13h AH=42h: extended read via a Disk Address Packet.
 * Multi-sector transfers in one call. The stub loads SI with the
 * packet's physical address; segment comes from DS = 0. The drive
 * number goes in DL (BX is unused by this service). Success is judged
 * by the returned registers (the trampoline's flag capture is
 * unreliable): a successful extended read returns AX = 0. */
static int bios_read_edd(uint32_t lba, void *buf, uint32_t nsect)
{
    dap_fill(lba, (uint32_t)(unsigned long)buf, nsect);
    bios_call(0x4200, 0, 0, bios_drive, DAP_ADDR, 0, 0);
    return (REG16(RES_AX) != 0) ? -1 : 0;
}

/* int 13h AH=43h: extended write via a Disk Address Packet - the LBA
 * counterpart of the AH=42h read. This is the write path that makes
 * filesystem changes persist through USB/IDE drives in legacy boot;
 * the legacy CHS write (AH=03h) below is only a fallback. Same DAP
 * rules and same register-based success check as the read. */
static int bios_write_edd(uint32_t lba, const void *buf, uint32_t nsect)
{
    dap_fill(lba, (uint32_t)(unsigned long)buf, nsect);
    bios_call(0x4300, 0, 0, bios_drive, DAP_ADDR, 0, 0);
    return (REG16(RES_AX) != 0) ? -1 : 0;
}

/* Pack the cylinder/sector into CX for the CHS services: CH = low 8
 * bits of the cylinder, CL bits 0-5 = sector, CL bits 6-7 = the top 2
 * bits of the cylinder. */
static uint16_t chs_cx(const struct chs *c)
{
    return (uint16_t)(((uint32_t)(c->cyl & 0xFF) << 8) |
                      (((c->cyl >> 8) & 0xC0) | c->sector));
}

/* CHS fallback read (int 13h AH=02h), one sector per call. Works
 * without the LBA extensions; fine for the small LBA range Qwnix
 * uses. The buffer is bounced through BOUNCE_ADDR because ES:BX cannot
 * address above 64 KiB. */
static int bios_read_chs(uint32_t lba, void *buf, uint32_t nsect)
{
    uint16_t heads, secs;
    if (bios_geometry(&heads, &secs))
        return -1;

    uint8_t *bounce = (uint8_t *)(unsigned long)BOUNCE_ADDR;
    uint8_t *p = (uint8_t *)buf;
    for (uint32_t i = 0; i < nsect; i++) {
        struct chs c;
        if (lba_to_chs(lba + i, heads, secs, &c))
            return -1;
        uint16_t dx = (uint16_t)((c.head << 8) | bios_drive);
        bios_call(0x0201, (uint16_t)BOUNCE_ADDR, chs_cx(&c), dx, 0, 0, 0);
        /* The trampoline's flag capture is unreliable (constant 0x0093
         * even on successful calls), so judge the read by the returned
         * registers: AH = 0 on success, AX = sectors read. */
        if ((REG16(RES_AX) >> 8) != 0 ||
            (REG16(RES_AX) & 0xFF) != (uint16_t)(i + 1))
            return -1;
        memcpy(p, bounce, 512);
        p += 512;
    }
    return 0;
}

static int bios_read(uint32_t lba, void *buf, uint32_t nsect)
{
    return edd ? bios_read_edd(lba, buf, nsect) : bios_read_chs(lba, buf, nsect);
}

/* CHS write (int 13h AH=03h), one sector per call - the fallback for
 * BIOSes without the LBA extensions. The source sector is copied to
 * BOUNCE_ADDR first because ES:BX cannot reach above 64 KiB. */
static int bios_write_chs(uint32_t lba, const void *buf, uint32_t nsect)
{
    uint16_t heads, secs;
    if (bios_geometry(&heads, &secs))
        return -1;

    uint8_t *bounce = (uint8_t *)(unsigned long)BOUNCE_ADDR;
    const uint8_t *p = (const uint8_t *)buf;
    for (uint32_t i = 0; i < nsect; i++) {
        struct chs c;
        if (lba_to_chs(lba + i, heads, secs, &c))
            return -1;
        uint16_t dx = (uint16_t)((c.head << 8) | bios_drive);
        memcpy(bounce, p, 512);
        bios_call(0x0301, (uint16_t)BOUNCE_ADDR, chs_cx(&c), dx, 0, 0, 0);
        /* The trampoline's flag capture is unreliable (constant 0x0093
         * even on successful calls), so judge the write by the returned
         * registers: AH = 0 on success, AX = sectors written. */
        if ((REG16(RES_AX) >> 8) != 0 ||
            (REG16(RES_AX) & 0xFF) != (uint16_t)(i + 1))
            return -1;
        p += 512;
    }
    return 0;
}

static int bios_write(uint32_t lba, const void *buf, uint32_t nsect)
{
    if (edd)
        return bios_write_edd(lba, buf, nsect);
    return bios_write_chs(lba, buf, nsect);
}

/* --- EDD detection by exercise, not handshake ---
 *
 * The int 13h AH=41h "extensions present" query cannot be trusted
 * through this trampoline: its success bit is the carry flag, and the
 * flag capture reads back a constant 0x0093 whatever happened, so the
 * only usable signal is the returned registers - and SeaBIOS answers
 * AH=41h with AX=0 / BX=0xAA55, which a strict "AX must be 0x55AA"
 * test rejects. The result is that EDD gets reported absent even
 * though the AH=42h/43h LBA services work perfectly (stage 2 of the
 * boot loader uses AH=42h to load this very kernel).
 *
 * So detect EDD by exercising it instead: an extended read of LBA 0
 * must transfer AND return the boot signature, and an extended write
 * must round-trip through a scratch sector. Both are real transfers,
 * so a "yes" means the LBA path genuinely works end to end. */

/* Extended read of LBA 0 that also checks the boot-sector signature
 * came back. Returns 1 when the AH=42h path transfers correctly. */
static int bios_edd_read_probe(void)
{
    if (bios_read_edd(0, probe_buf, 1) != 0)
        return 0;
    uint16_t sig = *(uint16_t *)(unsigned long)(probe_buf + 510);
    return (sig == 0x55AA || sig == 0xAA55);
}

/* Round-trip a known pattern through the extended-write path on a
 * scratch sector. LBA 2047 lies in the unused gap between the kernel
 * region (ends at 1023) and the filesystem region (starts at 2048),
 * so writing it disturbs nothing. Returns 1 when AH=43h writes land. */
static int bios_edd_write_probe(void)
{
    static uint8_t pat[512] __attribute__((aligned(1024)));
    static uint8_t back[512] __attribute__((aligned(1024)));
    for (int i = 0; i < 512; i++)
        pat[i] = (uint8_t)(i * 7 + 0x5A);
    if (bios_write_edd(2047, pat, 1) != 0)
        return 0;
    if (bios_read_edd(2047, back, 1) != 0)
        return 0;
    return memcmp(back, pat, 512) == 0;
}

int disk_init(void)
{
    backend = 0;

    /* The 16-bit stub must execute below 64 KiB (a 16-bit code
     * segment cannot address above it), so copy it to 0x6000 - free
     * conventional memory below the boot area. */
    memcpy((void *)(unsigned long)STUB_ADDR, stub16_start, STUB_COPY_SIZE);

    /* boot2.asm saved the drive the BIOS booted us from; 0 means it
     * was not recorded (or we were not BIOS-booted) - fall back to
     * the first hard disk. */
    uint8_t drv = *(volatile uint8_t *)(unsigned long)BOOTDRV_ADDR;
    if (!drv)
        drv = 0x80;
    bios_drive = drv;

    /* Prefer BIOS services: they reach USB sticks and IDE/SATA disks
     * in legacy boot, and they use the drive we actually booted from.
     * Probe with a real read of LBA 0 so we never select a backend
     * that cannot transfer. Success is judged by the returned
     * registers (the trampoline's flag capture is unreliable). */

    /* Preferred path: EDD (int 13h LBA extensions). Probe with a real
     * extended read of LBA 0 and a scratch-sector write round-trip so
     * we only commit when the whole LBA path genuinely works. */
    if (bios_edd_read_probe() && bios_edd_write_probe()) {
        edd = 1;
        backend = DISK_BIOS;
        kprintf("disk: BIOS int13h (drive 0x%02X), EDD reads+writes\n", drv);
        return backend;
    }

    /* No usable EDD: fall back to legacy CHS (int 13h AH=02h/03h).
     * Probe with a CHS read of LBA 0 (edd is 0, so bios_read uses
     * CHS). A successful transfer that returns the boot signature
     * proves the legacy path works for the small LBA range Qwnix
     * uses; anything else falls through to ATA. */
    edd = 0;
    int bios_ok = bios_read(0, probe_buf, 1) == 0;
    if (bios_ok) {
        /* boot sector signature at offset 510 proves the read
         * really transferred */
        uint16_t sig = *(uint16_t *)(unsigned long)(probe_buf + 510);
        if (sig == 0x55AA || sig == 0xAA55) {
            backend = DISK_BIOS;
            kprintf("disk: BIOS int13h (drive 0x%02X), CHS reads\n", drv);
            return backend;
        }
        /* the BIOS read returned data but no boot-sector signature -
         * this drive is not a real boot disk (or the read path is
         * mis-reporting). Do not commit to it. */
        kprintf("disk: BIOS int13h probe failed (no boot sig) - "
                "falling back to ATA\n");
    } else {
        kprintf("disk: BIOS int13h probe failed (transfer error) - "
                "falling back to ATA\n");
    }

    /* Fallback: direct ATA (works when booted without BIOS disk
     * services, e.g. QEMU -kernel). The IDENTIFY probe makes sure we
     * only touch a real disk. */
    if (ata_probe() >= 0) {
        backend = DISK_ATA;
        kprintf("disk: ATA master at 0x1F0\n");
        return backend;
    }

    kprintf("disk: no disk detected\n");
    return -1;
}

int disk_read(uint32_t lba, void *buf, uint32_t nsect)
{
    if (backend == DISK_BIOS)
        return bios_read(lba, buf, nsect);
    if (backend == DISK_ATA)
        return ata_read(lba, buf, nsect);
    return -1;
}

int disk_write(uint32_t lba, const void *buf, uint32_t nsect)
{
    if (backend == DISK_BIOS)
        return bios_write(lba, buf, nsect);
    if (backend == DISK_ATA)
        return ata_write(lba, buf, nsect);
    return -1;
}

int disk_backend(void)
{
    return backend;
}

const char *disk_name(void)
{
    if (backend == DISK_BIOS)
        return "BIOS int13h";
    if (backend == DISK_ATA)
        return "ATA 0x1F0";
    return "no disk";
}