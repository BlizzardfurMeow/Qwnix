#include "fs.h"
#include "disk.h"
#include "rtc.h"
#include "console.h"
#include "string.h"
#include "types.h"
#include "userspace.h"
#include "auth.h"

/* ------------------------------------------------------------------ ----
 * Minimal ext2 (rev 0, no journal) reader/writer.
 *
 * Disk layout (must match include/fs.h and tools/mkimage.py):
 *
 *      0        boot sector (stage 1)
 *      1-3      stage-2 loader
 *      4-1023   kernel binary
 *   2048-16383  ext2 filesystem region (7168 x 1024-byte blocks)
 *
 * Within the ext2 region:
 *   block 1     superblock (magic 0xEF53 at byte offset 56)
 *   block 2     group descriptor table (single group, 32-byte entry)
 *   block 3     block bitmap (7168 bits)
 *   block 4     inode bitmap (256 bits)
 *   blocks 5-36 inode table (256 inodes x 128 bytes)
 *   blocks 37+  file/directory data
 *
 * Only what Qwnix needs is implemented: 12 direct + single
 * indirect blocks per file (max 268 KiB), single-level directories,
 * no journaling, no extended attributes. Every change is written
 * through to the disk immediately and the superblock, group
 * descriptor and bitmaps stay consistent, so the region can be
 * mounted on a Linux host:
 *
 *   sudo mount -o loop,offset=$((2048*512)) qwnix.img /mnt
 * ------------------------------------------------------------------ */

#define EXT2_MAGIC    0xEF53

#define S_IFDIR       0x4000
#define S_IFREG       0x8000

#define INODE_SIZE    128
#define INODES_TOTAL  256
#define FIRST_INO     11          /* inodes 1-10 are reserved by ext2 */
#define INODE_TABLE_BLOCKS \
    (INODES_TOTAL * INODE_SIZE / FS_BLOCK_SIZE)      /* 32 */

#define BLK_SUPER     1
#define BLK_GDT       2
#define BLK_BBMAP     3
#define BLK_IBMAP     4
#define BLK_ITAB      5
#define BLK_DATA0     (BLK_ITAB + INODE_TABLE_BLOCKS)       /* 37 */

/* ---- on-disk structures (little-endian, packed) ---- */

/* ext2 superblock, fields up to volume_name (0x84 bytes); the rest of
 * the block stays zero. Field offsets follow the Linux ext2/ext4
 * layout: magic lands at 0x38. */
typedef struct {
    uint32_t inodes_count;        /* 0x00 */
    uint32_t blocks_count;        /* 0x04 */
    uint32_t r_blocks_count;      /* 0x08 */
    uint32_t free_blocks_count;   /* 0x0C */
    uint32_t free_inodes_count;   /* 0x10 */
    uint32_t first_data_block;    /* 0x14 */
    uint32_t log_block_size;      /* 0x18: 0 = 1024-byte blocks */
    uint32_t log_frag_size;       /* 0x1C */
    uint32_t blocks_per_group;    /* 0x20 */
    uint32_t frags_per_group;     /* 0x24 */
    uint32_t inodes_per_group;    /* 0x28 */
    uint32_t mtime;               /* 0x2C */
    uint32_t wtime;               /* 0x30 */
    uint16_t mnt_count;           /* 0x34 */
    uint16_t max_mnt_count;       /* 0x36 */
    uint16_t magic;               /* 0x38 */
    uint16_t state;               /* 0x3A */
    uint16_t errors;              /* 0x3C */
    uint16_t minor_rev_level;     /* 0x3E */
    uint32_t lastcheck;           /* 0x40 */
    uint32_t checkinterval;       /* 0x44 */
    uint16_t creator_os;          /* 0x46 */
    uint16_t rev_level;           /* 0x48 */
    uint16_t def_resuid;          /* 0x4A */
    uint16_t def_resgid;          /* 0x4C */
    uint16_t pad_4e;              /* 0x4E */
    uint32_t first_ino;           /* 0x50 */
    uint16_t inode_size;          /* 0x54 */
    uint16_t block_group_nr;      /* 0x56 */
    uint32_t feature_compat;      /* 0x58 */
    uint32_t feature_incompat;    /* 0x5C */
    uint32_t feature_ro_compat;   /* 0x60 */
    uint8_t  uuid[16];            /* 0x64 */
    char     volume_name[16];     /* 0x74 */
} ext2_super_t;

typedef struct {
    uint32_t block_bitmap;
    uint32_t inode_bitmap;
    uint32_t inode_table;
    uint16_t free_blocks_count;
    uint16_t free_inodes_count;
    uint16_t used_dirs_count;
    uint16_t pad;
    uint32_t reserved[3];
} ext2_gd_t;                      /* 32 bytes */

typedef struct {
    uint16_t mode;
    uint16_t uid;
    uint32_t size;
    uint32_t atime;
    uint32_t ctime;
    uint32_t mtime;
    uint32_t dtime;
    uint16_t gid;
    uint16_t links;
    uint32_t blocks;              /* in 512-byte units */
    uint32_t flags;
    uint32_t osd1;
    uint32_t block[15];           /* 12 direct, 1 single indirect, ... */
    uint32_t generation;
    uint32_t file_acl;
    uint32_t dir_acl;
    uint32_t faddr;
    uint8_t  osd2[12];
} ext2_inode_t;                   /* 128 bytes */

typedef struct {
    uint32_t inode;
    uint16_t rec_len;
    uint16_t name_len;
    /* the name follows immediately, padded to a 4-byte boundary */
} ext2_dirent_t;                  /* 8-byte header */

/* ---- in-memory state ---- */

static ext2_super_t sb;
static ext2_gd_t gd;
static uint8_t block_bmap[FS_TOTAL_BLOCKS / 8];     /* 896 bytes */
static uint8_t inode_bmap[INODES_TOTAL / 8];        /* 32 bytes */
static int sb_dirty, gd_dirty, bmap_dirty, imap_dirty;
static int fs_ready;

/* Block buffers: 1024-aligned so a 1024-byte int13h transfer can
 * never cross a 64 KiB boundary. */
static uint8_t blkbuf[FS_BLOCK_SIZE] __attribute__((aligned(1024)));
static uint8_t indir_buf[FS_BLOCK_SIZE] __attribute__((aligned(1024)));
static uint8_t indir2_buf[FS_BLOCK_SIZE] __attribute__((aligned(1024)));
static uint8_t scratch[FS_BLOCK_SIZE] __attribute__((aligned(1024)));

static int ext2_wr_inode(int ino, const ext2_inode_t *di);
static int ext2_zero_inode(int ino);

/* ---- low-level block IO with a block cache ----
 *
 * A fully associative LRU cache of FS blocks sits in front of every
 * read and write. Reads that hit never touch the disk - inode-table
 * blocks, bitmaps, directory blocks and file data are re-read
 * constantly by ls, cat and the shell. Writes stay write-through:
 * the block still goes to the disk immediately (verified by a raw
 * read-back below), then the cached copy is refreshed, so durability
 * and the selftest's raw-disk checks are unaffected. A failed write
 * invalidates the cached copy rather than leaving it stale. */

#define CACHE_BLOCKS 32

static uint8_t cdata[CACHE_BLOCKS][FS_BLOCK_SIZE]
    __attribute__((aligned(1024)));
static uint32_t clbn[CACHE_BLOCKS];       /* physical block number   */
static uint8_t  cvalid[CACHE_BLOCKS];
static uint32_t cage[CACHE_BLOCKS];       /* LRU stamp, lower = older */
static uint32_t cseq;
static uint32_t cache_hits, cache_misses;

static int ext2_rd_raw(uint32_t bn, void *buf)
{
    return disk_read(FS_BASE_LBA + bn * FS_BLOCK_SECTORS, buf,
                     FS_BLOCK_SECTORS);
}

/* Find bn in the cache and refresh its LRU stamp; -1 when absent. */
static int cache_find(uint32_t bn)
{
    for (int i = 0; i < CACHE_BLOCKS; i++) {
        if (cvalid[i] && clbn[i] == bn) {
            cage[i] = ++cseq;
            return i;
        }
    }
    return -1;
}

/* A free slot, or the oldest valid one when the cache is full. */
static int cache_victim(void)
{
    for (int i = 0; i < CACHE_BLOCKS; i++)
        if (!cvalid[i])
            return i;
    int v = 0;
    for (int i = 1; i < CACHE_BLOCKS; i++)
        if (cage[i] < cage[v])
            v = i;
    return v;
}

/* Insert or refresh bn with data. Callers use this only after the
 * disk copy is confirmed, so the cache never runs ahead of the disk. */
static void cache_put(uint32_t bn, const void *data)
{
    int s = cache_find(bn);
    if (s < 0)
        s = cache_victim();
    memcpy(cdata[s], data, FS_BLOCK_SIZE);
    clbn[s] = bn;
    cvalid[s] = 1;
    cage[s] = ++cseq;
}

static void cache_invalidate(uint32_t bn)
{
    for (int i = 0; i < CACHE_BLOCKS; i++)
        if (cvalid[i] && clbn[i] == bn)
            cvalid[i] = 0;
}

static void cache_clear(void)
{
    memset(cvalid, 0, sizeof(cvalid));
}

static int ext2_rd(uint32_t bn, void *buf)
{
    int s = cache_find(bn);
    if (s >= 0) {
        cache_hits++;
        memcpy(buf, cdata[s], FS_BLOCK_SIZE);
        return 0;
    }
    cache_misses++;
    int v = cache_victim();
    if (ext2_rd_raw(bn, cdata[v]))
        return -1;
    clbn[v] = bn;
    cvalid[v] = 1;
    cage[v] = ++cseq;
    memcpy(buf, cdata[v], FS_BLOCK_SIZE);
    return 0;
}

static int ext2_wr(uint32_t bn, const void *buf)
{
    uint32_t lba = FS_BASE_LBA + bn * FS_BLOCK_SECTORS;
    if (disk_write(lba, buf, FS_BLOCK_SECTORS)) {
        cache_invalidate(bn);
        return -1;
    }
    /* Verify the write landed: some BIOS CHS write paths report
     * success without transferring (or transfer to the wrong place),
     * which would silently corrupt the filesystem. Read the block
     * back - raw, bypassing the cache - and compare; retry once on
     * mismatch. */
    static uint8_t vbuf[FS_BLOCK_SIZE] __attribute__((aligned(1024)));
    for (int attempt = 0; attempt < 2; attempt++) {
        if (disk_read(lba, vbuf, FS_BLOCK_SECTORS)) {
            cache_invalidate(bn);
            return -1;
        }
        if (memcmp(vbuf, buf, FS_BLOCK_SIZE) == 0) {
            cache_put(bn, buf);            /* write-through refresh */
            return 0;
        }
        if (attempt == 0)
            disk_write(lba, buf, FS_BLOCK_SECTORS);   /* retry */
    }
    kprintf("fs: write verify failed (block %u) - disk may be failing\n", bn);
    cache_invalidate(bn);
    return -1;
}

int fs_cache_hits(void)   { return (int)cache_hits; }
int fs_cache_misses(void) { return (int)cache_misses; }

/* ---- bitmaps ---- */

static int bb_test(uint32_t b)
{
    return (block_bmap[b >> 3] >> (b & 7)) & 1;
}

static void bb_set(uint32_t b)
{
    block_bmap[b >> 3] |= (uint8_t)(1u << (b & 7));
    bmap_dirty = 1;
}

static void bb_clear(uint32_t b)
{
    block_bmap[b >> 3] &= (uint8_t)~(1u << (b & 7));
    bmap_dirty = 1;
}

static int ib_test(uint32_t ino)
{
    return (inode_bmap[(ino - 1) >> 3] >> ((ino - 1) & 7)) & 1;
}

static void ib_set(uint32_t ino)
{
    inode_bmap[(ino - 1) >> 3] |= (uint8_t)(1u << ((ino - 1) & 7));
    imap_dirty = 1;
}

static void ib_clear(uint32_t ino)
{
    inode_bmap[(ino - 1) >> 3] &= (uint8_t)~(1u << ((ino - 1) & 7));
    imap_dirty = 1;
}

/* ---- allocation ---- */

static int ext2_alloc_block(void)
{
    for (uint32_t b = BLK_DATA0; b < FS_TOTAL_BLOCKS; b++) {
        if (!bb_test(b)) {
            bb_set(b);
            sb.free_blocks_count--;
            gd.free_blocks_count--;
            sb_dirty = gd_dirty = 1;
            return (int)b;
        }
    }
    return -1;
}

static void ext2_free_block(uint32_t b)
{
    if (b < BLK_DATA0 || b >= FS_TOTAL_BLOCKS)
        return;
    if (bb_test(b)) {
        bb_clear(b);
        sb.free_blocks_count++;
        gd.free_blocks_count++;
        sb_dirty = gd_dirty = 1;
    }
}

static int ext2_alloc_inode(void)
{
    for (uint32_t i = FIRST_INO; i <= INODES_TOTAL; i++) {
        if (!ib_test(i)) {
            ib_set(i);
            sb.free_inodes_count--;
            gd.free_inodes_count--;
            sb_dirty = gd_dirty = 1;
            /* clear the on-disk slot: a stale block[] pointer here
             * would be treated as a real allocation by ext2_map() */
            ext2_zero_inode((int)i);
            return (int)i;
        }
    }
    return -1;
}

static void ext2_free_inode(uint32_t ino)
{
    if (ino >= 1 && ino <= INODES_TOTAL && ib_test(ino)) {
        ib_clear(ino);
        sb.free_inodes_count++;
        gd.free_inodes_count++;
        sb_dirty = gd_dirty = 1;
    }
}

/* ---- inode IO ---- */

static int ext2_rd_inode(int ino, ext2_inode_t *di)
{
    if (ino < 1 || ino > INODES_TOTAL)
        return -1;
    uint32_t off = (uint32_t)(ino - 1) * INODE_SIZE;
    uint32_t blk = BLK_ITAB + off / FS_BLOCK_SIZE;
    if (ext2_rd(blk, scratch))
        return -1;
    memcpy(di, scratch + off % FS_BLOCK_SIZE, sizeof(*di));
    return 0;
}

static int ext2_wr_inode(int ino, const ext2_inode_t *di)
{
    if (ino < 1 || ino > INODES_TOTAL)
        return -1;
    uint32_t off = (uint32_t)(ino - 1) * INODE_SIZE;
    uint32_t blk = BLK_ITAB + off / FS_BLOCK_SIZE;
    if (ext2_rd(blk, scratch))
        return -1;
    memcpy(scratch + off % FS_BLOCK_SIZE, di, sizeof(*di));
    return ext2_wr(blk, scratch);
}

/* Zero the on-disk slot of a freshly allocated inode. A stale (or
 * corrupted) block[] pointer left in an unused slot would otherwise
 * be picked up by ext2_map() on the first access and turn into a
 * write to a bogus disk block. */
static int ext2_zero_inode(int ino)
{
    ext2_inode_t z;
    memset(&z, 0, sizeof(z));
    return ext2_wr_inode(ino, &z);
}

/* ---- block mapping: 12 direct + single indirect + double indirect ----
 *
 * lbn 0..11      -> direct (inode block[0..11])
 * lbn 12..267    -> single indirect (block[12] -> 256 data pointers)
 * lbn 268..      -> double indirect (block[13] -> 256 single-indirect
 *                   blocks, each covering 256 data pointers) */

static int ext2_map(int ino, uint32_t lbn, int alloc, uint32_t *out)
{
    ext2_inode_t di;
    if (ext2_rd_inode(ino, &di))
        return -1;

    if (lbn < 12) {
        uint32_t p = di.block[lbn];
        if (p >= FS_TOTAL_BLOCKS) {     /* corrupt/stale pointer: treat
                                         * as unallocated rather than
                                         * writing to a bogus block */
            p = 0;
            di.block[lbn] = 0;
        }
        if (!p && alloc) {
            p = (uint32_t)ext2_alloc_block();
            if (p <= 0)
                return -1;
            di.block[lbn] = p;
            di.blocks += FS_BLOCK_SIZE / 512;
            if (ext2_wr_inode(ino, &di))
                return -1;
        }
        *out = p;
        return 0;
    }

    lbn -= 12;
    if (lbn >= 256) {
        /* double indirect: lbn2 indexes the 256x256 data region */
        uint32_t lbn2 = lbn - 256;
        if (lbn2 >= 256u * 256u)
            return -1;                    /* beyond double-indirect range */
        uint32_t i1 = lbn2 / 256;         /* which single-indirect block */
        uint32_t i2 = lbn2 % 256;         /* which slot inside it */

        uint32_t dind = di.block[13];
        if (dind >= FS_TOTAL_BLOCKS) {    /* corrupt pointer: re-allocate */
            dind = 0;
            di.block[13] = 0;
        }
        if (!dind) {
            if (!alloc) {
                *out = 0;
                return 0;
            }
            dind = (uint32_t)ext2_alloc_block();
            if (dind <= 0)
                return -1;
            di.block[13] = dind;
            di.blocks += FS_BLOCK_SIZE / 512;
            if (ext2_wr_inode(ino, &di))
                return -1;
            memset(scratch, 0, FS_BLOCK_SIZE);
            if (ext2_wr(dind, scratch))
                return -1;
        }
        if (ext2_rd(dind, indir_buf))
            return -1;
        uint32_t s;
        memcpy(&s, indir_buf + i1 * 4, 4);
        if (s >= FS_TOTAL_BLOCKS)         /* corrupt pointer */
            s = 0;
        if (!s) {
            if (!alloc) {
                *out = 0;
                return 0;
            }
            s = (uint32_t)ext2_alloc_block();
            if (s <= 0)
                return -1;
            memcpy(indir_buf + i1 * 4, &s, 4);
            if (ext2_wr(dind, indir_buf))
                return -1;
            memset(scratch, 0, FS_BLOCK_SIZE);
            if (ext2_wr(s, scratch))      /* fresh single-indirect block */
                return -1;
        }
        if (ext2_rd(s, indir2_buf))
            return -1;
        uint32_t p;
        memcpy(&p, indir2_buf + i2 * 4, 4);
        if (p >= FS_TOTAL_BLOCKS)
            p = 0;
        if (!p && alloc) {
            p = (uint32_t)ext2_alloc_block();
            if (p <= 0)
                return -1;
            memcpy(indir2_buf + i2 * 4, &p, 4);
            if (ext2_wr(s, indir2_buf))
                return -1;
        }
        *out = p;
        return 0;
    }

    /* single indirect */
    uint32_t ind = di.block[12];
    if (ind >= FS_TOTAL_BLOCKS) {      /* corrupt pointer: re-allocate */
        ind = 0;
        di.block[12] = 0;
    }
    if (!ind) {
        if (!alloc) {
            *out = 0;
            return 0;
        }
        ind = (uint32_t)ext2_alloc_block();
        if (ind <= 0)
            return -1;
        di.block[12] = ind;
        di.blocks += FS_BLOCK_SIZE / 512;
        if (ext2_wr_inode(ino, &di))
            return -1;
        memset(scratch, 0, FS_BLOCK_SIZE);
        if (ext2_wr(ind, scratch))    /* fresh indirect block: all zero */
            return -1;
    }
    if (ext2_rd(ind, indir_buf))
        return -1;
    uint32_t p;
    memcpy(&p, indir_buf + lbn * 4, 4);
    if (!p && alloc) {
        p = (uint32_t)ext2_alloc_block();
        if (p <= 0)
            return -1;
        memcpy(indir_buf + lbn * 4, &p, 4);
        if (ext2_wr(ind, indir_buf))
            return -1;
    }
    *out = p;
    return 0;
}

/* Free every data block of a file (used by truncate and remove). */
static void ext2_free_data(int ino, uint32_t size)
{
    ext2_inode_t di;
    if (ext2_rd_inode(ino, &di))
        return;
    uint32_t total = (size + FS_BLOCK_SIZE - 1) / FS_BLOCK_SIZE;

    /* direct blocks */
    for (uint32_t lbn = 0; lbn < total && lbn < 12; lbn++) {
        if (di.block[lbn]) {
            ext2_free_block(di.block[lbn]);
            di.block[lbn] = 0;
        }
    }

    /* single-indirect */
    if (total > 12 && di.block[12]) {
        uint32_t ind = di.block[12];
        if (ext2_rd(ind, indir_buf) == 0) {
            for (uint32_t lbn = 12; lbn < total && lbn - 12 < 256; lbn++) {
                uint32_t p;
                memcpy(&p, indir_buf + (lbn - 12) * 4, 4);
                if (p)
                    ext2_free_block(p);
            }
        }
        ext2_free_block(ind);
        di.block[12] = 0;
    }

    /* double-indirect */
    if (total > 268 && di.block[13]) {
        uint32_t dind = di.block[13];
        if (ext2_rd(dind, indir_buf) == 0) {
            for (uint32_t i1 = 0; i1 < 256; i1++) {
                uint32_t base = 268u + i1 * 256u;   /* first lbn of this subblock */
                if (base >= total)
                    break;
                uint32_t s;
                memcpy(&s, indir_buf + i1 * 4, 4);
                if (!s)
                    continue;
                if (ext2_rd(s, indir2_buf) == 0) {
                    for (uint32_t i2 = 0; i2 < 256; i2++) {
                        uint32_t lbn = base + i2;
                        if (lbn >= total)
                            break;
                        uint32_t p;
                        memcpy(&p, indir2_buf + i2 * 4, 4);
                        if (p)
                            ext2_free_block(p);
                    }
                }
                ext2_free_block(s);
            }
        }
        ext2_free_block(dind);
        di.block[13] = 0;
    }

    di.blocks = 0;
    ext2_wr_inode(ino, &di);
}

/* ---- write-through of the metadata ---- */

static uint32_t ext2_now(void);     /* defined below */

static int ext2_flush(void)
{
    int rc = 0;
    if (bmap_dirty) {
        memset(scratch, 0, FS_BLOCK_SIZE);
        memcpy(scratch, block_bmap, sizeof(block_bmap));
        rc |= ext2_wr(BLK_BBMAP, scratch);
        bmap_dirty = 0;
    }
    if (imap_dirty) {
        memset(scratch, 0, FS_BLOCK_SIZE);
        memcpy(scratch, inode_bmap, sizeof(inode_bmap));
        rc |= ext2_wr(BLK_IBMAP, scratch);
        imap_dirty = 0;
    }
    if (gd_dirty) {
        memset(scratch, 0, FS_BLOCK_SIZE);
        memcpy(scratch, &gd, sizeof(gd));
        rc |= ext2_wr(BLK_GDT, scratch);
        gd_dirty = 0;
    }
    if (sb_dirty) {
        sb.wtime = ext2_now();
        memset(scratch, 0, FS_BLOCK_SIZE);
        memcpy(scratch, &sb, sizeof(sb));
        rc |= ext2_wr(BLK_SUPER, scratch);
        sb_dirty = 0;
    }
    return rc;
}

/* ---- directory walking ----
 *
 * A directory is a sequence of ext2_dirent_t entries tiled across its
 * data blocks by rec_len. The callback receives each entry's inode,
 * name (not NUL-terminated - use name_len) and name length, and
 * returns nonzero to stop the walk. ext2_dir_walk returns 1 when the
 * callback stopped it, 0 when the whole directory was walked, -1 on
 * error. Deleted entries (inode == 0) are skipped but their rec_len
 * keeps the chain walkable. */

typedef int (*dir_cb_t)(uint32_t ino, const char *name, uint16_t name_len,
                        void *ud);

static int ext2_dir_walk(int dir_ino, dir_cb_t fn, void *ud)
{
    ext2_inode_t di;
    if (ext2_rd_inode(dir_ino, &di))
        return -1;
    uint32_t total = di.size;

    for (uint32_t lbn = 0; lbn * FS_BLOCK_SIZE < total; lbn++) {
        uint32_t phys;
        if (ext2_map(dir_ino, lbn, 0, &phys) || !phys)
            return -1;
        if (ext2_rd(phys, blkbuf))
            return -1;

        uint32_t off = lbn * FS_BLOCK_SIZE;
        uint32_t blim = total - off;
        if (blim > FS_BLOCK_SIZE)
            blim = FS_BLOCK_SIZE;
        uint32_t boff = 0;
        while (boff + 8 <= blim) {
            ext2_dirent_t *de = (ext2_dirent_t *)(blkbuf + boff);
            uint16_t rl = de->rec_len;
            if (rl < 8)
                break;                    /* malformed: stop this block */
            if (de->inode) {
                uint16_t nl = de->name_len;
                if (nl > blim - 8 - boff)
                    break;
                if (fn(de->inode, (const char *)blkbuf + boff + 8, nl, ud))
                    return 1;
            }
            boff += rl;
        }
    }
    return 0;
}

static int is_dot_entry(const char *name, uint16_t nl)
{
    if (nl == 1 && name[0] == '.')
        return 1;                         /* "." */
    if (nl == 2 && name[0] == '.' && name[1] == '.')
        return 1;                         /* ".." */
    return 0;
}

/* find an entry by name */
struct find_data {
    const char *name;
    uint16_t name_len;
    int ino;
    int found;
};

static int find_cb(uint32_t ino, const char *name, uint16_t nl, void *ud)
{
    struct find_data *f = ud;
    if (nl == f->name_len && memcmp(name, f->name, nl) == 0) {
        f->ino = (int)ino;
        f->found = 1;
        return 1;
    }
    return 0;
}

static int ext2_dir_find(int dir_ino, const char *name)
{
    struct find_data f;
    memset(&f, 0, sizeof(f));
    f.name = name;
    f.name_len = (uint16_t)strlen(name);
    int rc = ext2_dir_walk(dir_ino, find_cb, &f);
    if (rc < 0)
        return -1;
    return f.found ? f.ino : -1;
}

/* count entries (excluding "." and "..") */
struct count_data { int n; };

static int count_cb(uint32_t ino, const char *name, uint16_t nl, void *ud)
{
    (void)ino;
    if (is_dot_entry(name, nl))
        return 0;
    struct count_data *d = ud;
    d->n++;
    return 0;
}

static int ext2_dir_count(int dir_ino)
{
    struct count_data d = { 0 };
    ext2_dir_walk(dir_ino, count_cb, &d);
    return d.n;
}

/* Nth entry (excluding dots); returns its inode or -1 */
struct child_data { int want; int n; int ino; };

static int child_cb(uint32_t ino, const char *name, uint16_t nl, void *ud)
{
    if (is_dot_entry(name, nl))
        return 0;
    struct child_data *d = ud;
    d->n++;
    if (d->n == d->want) {
        d->ino = (int)ino;
        return 1;
    }
    return 0;
}

/* The idx-th entry (0-based, matching fs_child's contract), excluding
 * "." and ".."; returns its inode or -1. The walk numbers non-dot
 * entries from 1, so ask for position idx + 1. */
static int ext2_dir_child(int dir_ino, int idx)
{
    struct child_data d = { idx + 1, 0, -1 };
    ext2_dir_walk(dir_ino, child_cb, &d);
    return d.ino;
}

/* ---- parent / emptiness / name lookups ---- */

struct parent_data { uint32_t target; int found; };

static int parent_cb(uint32_t ino, const char *name, uint16_t nl, void *ud)
{
    (void)name; (void)nl;
    struct parent_data *d = ud;
    if (ino == d->target) {
        d->found = 1;
        return 1;
    }
    return 0;
}

/* ext2 inodes have no back-pointer, so locating a file's parent
 * means scanning every directory in the image. */
static int ext2_find_parent(int target)
{
    for (uint32_t i = 1; i <= INODES_TOTAL; i++) {
        if (!ib_test(i))
            continue;
        ext2_inode_t di;
        if (ext2_rd_inode((int)i, &di) < 0)
            continue;
        if (!(di.mode & S_IFDIR))
            continue;
        struct parent_data d;
        memset(&d, 0, sizeof(d));
        d.target = (uint32_t)target;
        if (ext2_dir_walk((int)i, parent_cb, &d) == 1)
            return (int)i;
    }
    return -1;
}

struct empty_data { int found; };

static int empty_cb(uint32_t ino, const char *name, uint16_t nl, void *ud)
{
    (void)ino;
    if (is_dot_entry(name, nl))
        return 0;
    struct empty_data *d = ud;
    d->found = 1;
    return 1;
}

static int ext2_dir_is_empty(int dir_ino)
{
    struct empty_data d = { 0 };
    int rc = ext2_dir_walk(dir_ino, empty_cb, &d);
    if (rc < 0)
        return 0;                     /* error: treat as not empty */
    return !d.found;
}

struct name_data { uint32_t target; char nm[FS_MAX_NAME]; int found; };

static int name_cb(uint32_t ino, const char *name, uint16_t nl, void *ud)
{
    struct name_data *d = ud;
    if (ino == d->target && nl < FS_MAX_NAME) {
        memcpy(d->nm, name, nl);
        d->nm[nl] = 0;
        d->found = 1;
        return 1;
    }
    return 0;
}

/* ---- "." / ".." entries ---- */

static int ext2_dir_get_dotdot(int dir_ino)
{
    uint32_t p;
    if (ext2_map(dir_ino, 0, 0, &p) || !p)
        return -1;
    if (ext2_rd(p, blkbuf))
        return -1;
    uint32_t off = 0;
    while (off + 8 <= FS_BLOCK_SIZE) {
        ext2_dirent_t *de = (ext2_dirent_t *)(blkbuf + off);
        uint16_t rl = de->rec_len;
        if (rl < 8)
            break;
        if (de->name_len == 2 && memcmp(blkbuf + off + 8, "..", 2) == 0)
            return (int)de->inode;
        off += rl;
    }
    return -1;
}

static int ext2_dir_set_dotdot(int dir_ino, int new_parent)
{
    uint32_t p;
    if (ext2_map(dir_ino, 0, 0, &p) || !p)
        return -1;
    if (ext2_rd(p, blkbuf))
        return -1;
    uint32_t off = 0;
    while (off + 8 <= FS_BLOCK_SIZE) {
        ext2_dirent_t *de = (ext2_dirent_t *)(blkbuf + off);
        uint16_t rl = de->rec_len;
        if (rl < 8)
            break;
        if (de->name_len == 2 && memcmp(blkbuf + off + 8, "..", 2) == 0) {
            de->inode = (uint32_t)new_parent;
            return ext2_wr(p, blkbuf);
        }
        off += rl;
    }
    return -1;
}

/* ---- directory mutation ---- */

/* Append `child` under `name` in directory `dir_ino`. The new entry
 * is carved out of the tail of the last entry whose record has slack
 * (the old entry keeps at least the space its own name needs); if no
 * entry has room, a new data block is appended. */
static int ext2_dir_add(int dir_ino, uint32_t child, const char *name)
{
    int nl = strlen(name);
    uint32_t need = (uint32_t)((8 + nl + 3) & ~3u);   /* name padded to 4 */
    ext2_inode_t di;
    if (ext2_rd_inode(dir_ino, &di))
        return -1;
    uint32_t total = di.size;
    if (total == 0)
        return -1;

    /* walk the directory; remember the LAST entry whose record is
     * big enough to be split for the new one (that keeps entries
     * packed inside the big slack records instead of spending a whole
     * new block per entry) */
    uint32_t cand_blk = 0, cand_pos = 0, cand_rl = 0;
    int have_cand = 0;
    for (uint32_t lbn = 0; lbn * FS_BLOCK_SIZE < total; lbn++) {
        uint32_t phys;
        if (ext2_map(dir_ino, lbn, 0, &phys) || !phys)
            return -1;
        if (ext2_rd(phys, blkbuf))
            return -1;
        uint32_t off = lbn * FS_BLOCK_SIZE;
        uint32_t blim = total - off;
        if (blim > FS_BLOCK_SIZE)
            blim = FS_BLOCK_SIZE;
        uint32_t boff = 0;
        while (boff + 8 <= blim) {
            ext2_dirent_t *de = (ext2_dirent_t *)(blkbuf + boff);
            uint16_t rl = de->rec_len;
            if (rl < 8)
                break;
            /* the split entry must keep at least the space its own
             * name needs, otherwise the new entry's header and name
             * overwrite it (and a rec_len below 8 would terminate
             * every directory walk at that point) */
            uint32_t omin = (uint32_t)((8 + de->name_len + 3) & ~3u);
            if (rl >= need + omin) {
                cand_blk = lbn;
                cand_pos = boff;
                cand_rl = rl;
                have_cand = 1;
            }
            boff += rl;
        }
    }

    if (have_cand) {
        /* split the candidate: the new entry ends exactly where the
         * candidate ended, and the candidate keeps its full name
         * space. Re-read the candidate's block: the walk above left
         * blkbuf holding the LAST block, not necessarily this one. */
        uint32_t phys;
        if (ext2_map(dir_ino, cand_blk, 0, &phys) || !phys)
            return -1;
        if (ext2_rd(phys, blkbuf))
            return -1;
        uint32_t newpos = cand_pos + cand_rl - need;
        ext2_dirent_t *old = (ext2_dirent_t *)(blkbuf + cand_pos);
        ext2_dirent_t *de = (ext2_dirent_t *)(blkbuf + newpos);
        old->rec_len = (uint16_t)(newpos - cand_pos);
        de->inode = child;
        de->rec_len = (uint16_t)need;
        de->name_len = (uint16_t)nl;
        memcpy(blkbuf + newpos + 8, name, nl);
        return ext2_wr(phys, blkbuf);
    }

    /* no room left: append a fresh block */
    uint32_t lbn_new = total / FS_BLOCK_SIZE;
    uint32_t p;
    if (ext2_map(dir_ino, lbn_new, 1, &p) < 0 || !p)
        return -1;
    if (ext2_rd_inode(dir_ino, &di))       /* map may have updated block[] */
        return -1;
    memset(blkbuf, 0, FS_BLOCK_SIZE);
    ext2_dirent_t *de = (ext2_dirent_t *)blkbuf;
    de->inode = child;
    de->rec_len = (uint16_t)need;
    de->name_len = (uint16_t)nl;
    memcpy(blkbuf + 8, name, nl);
    if (ext2_wr(p, blkbuf))
        return -1;
    di.size += FS_BLOCK_SIZE;
    if (ext2_wr_inode(dir_ino, &di))
        return -1;
    return 0;
}

/* Remove the entry named `name`. The previous entry absorbs the
 * deleted entry's rec_len when there is one; a deleted first entry
 * becomes a walkable hole (inode = 0, rec_len kept). */
static int ext2_dir_del(int dir_ino, const char *name)
{
    int nl = strlen(name);
    ext2_inode_t di;
    if (ext2_rd_inode(dir_ino, &di))
        return -1;
    uint32_t total = di.size;

    for (uint32_t lbn = 0; lbn * FS_BLOCK_SIZE < total; lbn++) {
        uint32_t phys;
        if (ext2_map(dir_ino, lbn, 0, &phys) || !phys)
            return -1;
        if (ext2_rd(phys, blkbuf))
            return -1;
        uint32_t off = lbn * FS_BLOCK_SIZE;
        uint32_t blim = total - off;
        if (blim > FS_BLOCK_SIZE)
            blim = FS_BLOCK_SIZE;
        uint32_t boff = 0;
        uint32_t prev_pos = 0;
        int have_prev = 0;
        while (boff + 8 <= blim) {
            ext2_dirent_t *de = (ext2_dirent_t *)(blkbuf + boff);
            uint16_t rl = de->rec_len;
            if (rl < 8)
                break;
            if (de->inode && de->name_len == (uint16_t)nl &&
                memcmp(blkbuf + boff + 8, name, nl) == 0) {
                if (have_prev) {
                    ext2_dirent_t *prev =
                        (ext2_dirent_t *)(blkbuf + prev_pos);
                    prev->rec_len = (uint16_t)(prev->rec_len + rl);
                    de->rec_len = 0;
                }
                de->inode = 0;
                de->name_len = 0;
                return ext2_wr(phys, blkbuf);
            }
            prev_pos = boff;
            have_prev = 1;
            boff += rl;
        }
    }
    return -1;
}

/* ---- permission checks (multiuser) ----
 * Classic owner/group/other rwx model against the current identity
 * (auth.h): root (uid 0) bypasses every check; otherwise the owner
 * bits apply to the file's owner, the group bits to members of its
 * group, and the other bits to everyone else. Before auth_init() runs
 * (format phase) the current uid is 0, so formatting seeds everything
 * as root and every check passes. */

/* Does the current user hold every bit of `perm` on `node`? */
static int node_perm(int node, int perm)
{
    if (!fs_ready || node <= 0)
        return 0;
    if (auth_current_uid() == 0)
        return 1;
    ext2_inode_t di;
    if (ext2_rd_inode(node, &di) < 0)
        return 0;
    if ((int)di.uid == auth_current_uid())
        return ((di.mode >> 6) & perm) == perm;     /* owner bits */
    if ((int)di.gid == auth_current_gid())
        return ((di.mode >> 3) & perm) == perm;     /* group bits */
    return (di.mode & perm) == perm;                /* other bits  */
}

/* Mutating a directory (creating/removing entries inside it) needs W|X
 * on the directory: write to add entries, search to reach them. */
static int perm_write_dir(int dir)
{
    return node_perm(dir, FS_PERM_W | FS_PERM_X);
}

/* Writing (or truncating) a file needs W on the file. */
static int perm_write_file(int node)
{
    return node_perm(node, FS_PERM_W);
}

int fs_mode(int node)
{
    ext2_inode_t di;
    if (!fs_ready || ext2_rd_inode(node, &di) < 0)
        return -1;
    return di.mode & 07777;
}

int fs_access(int node, int perm)
{
    return node_perm(node, perm) ? 1 : 0;
}

/* ---- public lookup API ---- */

int fs_type(int node)
{
    if (!fs_ready)
        return FS_TYPE_FREE;
    if (node <= 0 || node > INODES_TOTAL)
        return FS_TYPE_FREE;
    if (node == FS_ROOT_INO)
        return FS_TYPE_DIR;
    if (!ib_test((uint32_t)node))
        return FS_TYPE_FREE;
    ext2_inode_t di;
    if (ext2_rd_inode(node, &di) < 0)
        return FS_TYPE_FREE;
    if (di.mode & S_IFDIR)
        return FS_TYPE_DIR;
    if (di.mode & S_IFREG)
        return FS_TYPE_FILE;
    return FS_TYPE_FREE;
}

int fs_resolve(const char *path, int from)
{
    if (!fs_ready || !path[0])
        return -1;
    int node = (path[0] == '/')
             ? FS_ROOT_INO
             : ((from >= FS_ROOT_INO) ? from : FS_ROOT_INO);

    const char *p = path;
    while (*p) {
        while (*p == '/')
            p++;
        if (!*p)
            break;
        char tok[FS_MAX_NAME + 1];
        int n = 0;
        while (*p && *p != '/') {
            if (n >= FS_MAX_NAME)
                return -1;                 /* name too long */
            tok[n++] = *p++;
        }
        tok[n] = 0;
        if (!tok[0])
            continue;
        if (strcmp(tok, ".") == 0)
            continue;
        if (strcmp(tok, "..") == 0) {
            int par = fs_parent(node);
            if (par > 0)
                node = par;
            continue;
        }
        int child = ext2_dir_find(node, tok);
        if (child < 0)
            return -1;
        /* Descending into a child directory needs its search (x) bit -
         * but only when more path remains. The final component is not
         * traversed, so resolving it for read/stat needs only the
         * directory's own check, done by the caller. */
        const char *q = p;
        while (*q == '/')
            q++;
        if (*q && fs_type(child) == FS_TYPE_DIR &&
            !node_perm(child, FS_PERM_X))
            return -1;
        node = child;
    }
    return node;
}

int fs_resolve_parent(const char *path, int from, char *name_out)
{
    if (!fs_ready || !path[0] || !name_out)
        return -1;
    name_out[0] = 0;

    const char *slash = NULL;
    for (const char *p = path; *p; p++)
        if (*p == '/')
            slash = p;

    int parent;
    if (!slash) {
        parent = (from >= FS_ROOT_INO) ? from : FS_ROOT_INO;
    } else {
        char dir[160];
        int dl = (int)(slash - path);
        if (dl >= (int)sizeof(dir))
            return -1;
        memcpy(dir, path, dl);
        dir[dl] = 0;
        while (dl > 0 && dir[dl - 1] == '/')
            dir[--dl] = 0;
        if (!dl) {
            parent = FS_ROOT_INO;          /* "/foo" */
        } else {
            parent = fs_resolve(dir, from);
            if (parent < 0)
                return -1;
            if (fs_type(parent) != FS_TYPE_DIR)
                return -1;
        }
    }

    const char *nm = slash ? slash + 1 : path;
    int nl = strlen(nm);
    if (nl == 0 || nl >= FS_MAX_NAME)
        return -1;
    memcpy(name_out, nm, nl + 1);
    return parent;
}

int fs_find_child(int parent, const char *name)
{
    if (!fs_ready || !name[0] || fs_type(parent) != FS_TYPE_DIR)
        return -1;
    return ext2_dir_find(parent, name);
}

int fs_parent(int node)
{
    if (!fs_ready)
        return -1;
    if (node <= 0 || node > INODES_TOTAL)
        return -1;
    if (node == FS_ROOT_INO)
        return FS_ROOT_INO;
    ext2_inode_t di;
    if (ext2_rd_inode(node, &di) < 0)
        return -1;
    if (di.mode & S_IFDIR)
        return ext2_dir_get_dotdot(node);
    return ext2_find_parent(node);
}

int fs_size(int node)
{
    if (!fs_ready || fs_type(node) != FS_TYPE_FILE)
        return -1;
    ext2_inode_t di;
    if (ext2_rd_inode(node, &di) < 0)
        return -1;
    return (int)di.size;
}

const char *fs_name(int node)
{
    static char nm[FS_MAX_NAME];
    if (!fs_ready || node <= 0 || node > INODES_TOTAL)
        return "?";
    if (node == FS_ROOT_INO)
        return "/";
    int par = fs_parent(node);
    if (par < 0)
        return "?";
    struct name_data d;
    memset(&d, 0, sizeof(d));
    d.target = (uint32_t)node;
    if (ext2_dir_walk(par, name_cb, &d) < 0 || !d.found)
        return "?";
    memcpy(nm, d.nm, FS_MAX_NAME);
    return nm;
}

int fs_count_children(int node)
{
    if (!fs_ready || fs_type(node) != FS_TYPE_DIR)
        return 0;
    return ext2_dir_count(node);
}

int fs_child(int node, int idx)
{
    if (!fs_ready || fs_type(node) != FS_TYPE_DIR || idx < 0)
        return -1;
    return ext2_dir_child(node, idx);
}

/* ---- public mutation API ---- */

static int fs_name_valid(const char *name)
{
    int n = strlen(name);
    if (n == 0 || n >= FS_MAX_NAME)
        return 0;
    for (int i = 0; i < n; i++)
        if (name[i] == '/')
            return 0;
    return 1;
}

int fs_create_file(int parent, const char *name)
{
    if (!fs_ready || !fs_name_valid(name))
        return -1;
    if (fs_type(parent) != FS_TYPE_DIR)
        return -1;
    if (!perm_write_dir(parent))
        return -1;
    if (ext2_dir_find(parent, name) >= 0)
        return -1;

    int ino = ext2_alloc_inode();
    if (ino < 0)
        return -1;

    ext2_inode_t di;
    memset(&di, 0, sizeof(di));
    di.mode = (uint16_t)(S_IFREG | 0644);
    di.uid = (uint16_t)auth_current_uid();
    di.gid = (uint16_t)auth_current_gid();
    di.links = 1;
    uint32_t t = ext2_now();
    di.atime = di.ctime = di.mtime = t;
    if (ext2_wr_inode(ino, &di) < 0) {
        ext2_free_inode((uint32_t)ino);
        return -1;
    }
    if (ext2_dir_add(parent, (uint32_t)ino, name) < 0) {
        ext2_free_inode((uint32_t)ino);
        return -1;
    }
    ext2_flush();
    return ino;
}

int fs_mkdir(int parent, const char *name)
{
    if (!fs_ready || !fs_name_valid(name))
        return -1;
    if (fs_type(parent) != FS_TYPE_DIR)
        return -1;
    if (!perm_write_dir(parent))
        return -1;
    if (ext2_dir_find(parent, name) >= 0)
        return -1;

    int ino = ext2_alloc_inode();
    if (ino < 0)
        return -1;

    /* the directory's first data block holds "." and ".." */
    uint32_t p;
    if (ext2_map(ino, 0, 1, &p) < 0 || !p) {
        ext2_free_inode((uint32_t)ino);
        return -1;
    }
    memset(blkbuf, 0, FS_BLOCK_SIZE);
    ext2_dirent_t *de = (ext2_dirent_t *)blkbuf;
    de->inode = (uint32_t)ino;
    de->rec_len = 12;
    de->name_len = 1;
    blkbuf[8] = '.';
    de = (ext2_dirent_t *)(blkbuf + 12);
    de->inode = (uint32_t)parent;
    de->rec_len = (uint16_t)(FS_BLOCK_SIZE - 12);
    de->name_len = 2;
    memcpy(blkbuf + 20, "..", 2);
    if (ext2_wr(p, blkbuf) < 0) {
        ext2_free_block(p);
        ext2_free_inode((uint32_t)ino);
        return -1;
    }

    ext2_inode_t di;
    memset(&di, 0, sizeof(di));
    di.mode = (uint16_t)(S_IFDIR | 0755);
    di.uid = (uint16_t)auth_current_uid();
    di.gid = (uint16_t)auth_current_gid();
    di.links = 2;                       /* "." plus the parent's entry */
    di.size = FS_BLOCK_SIZE;
    di.blocks = FS_BLOCK_SIZE / 512;
    di.block[0] = p;
    uint32_t t = ext2_now();
    di.atime = di.ctime = di.mtime = t;
    if (ext2_wr_inode(ino, &di) < 0) {
        ext2_free_block(p);
        ext2_free_inode((uint32_t)ino);
        return -1;
    }

    /* the parent gains a directory link */
    ext2_inode_t pd;
    if (ext2_rd_inode(parent, &pd) == 0) {
        pd.links++;
        ext2_wr_inode(parent, &pd);
    }
    gd.used_dirs_count++;
    gd_dirty = 1;

    if (ext2_dir_add(parent, (uint32_t)ino, name) < 0) {
        ext2_free_block(p);
        ext2_free_inode((uint32_t)ino);
        return -1;
    }
    ext2_flush();
    return ino;
}

static int fs_write_body(int node, const char *data, int len, int append)
{
    if (!fs_ready || len < 0)
        return -1;
    if (fs_type(node) != FS_TYPE_FILE)
        return -1;
    if (!perm_write_file(node))
        return -1;

    ext2_inode_t di;
    if (ext2_rd_inode(node, &di) < 0)
        return -1;

    uint32_t start = append ? di.size : 0;
    uint32_t end = start + (uint32_t)len;
    if (end > FS_MAX_FILE)
        return -1;

    /* truncate: drop every data block, then rewrite from scratch */
    if (!append && di.size > 0) {
        ext2_free_data(node, di.size);
        if (ext2_rd_inode(node, &di) < 0)
            return -1;
    }

    for (uint32_t off = start; off < end; ) {
        uint32_t lbn = off / FS_BLOCK_SIZE;
        uint32_t p;
        if (ext2_map(node, lbn, 1, &p) < 0 || !p)
            return -1;
        if (ext2_rd(p, blkbuf) < 0)
            return -1;
        uint32_t boff = off % FS_BLOCK_SIZE;
        uint32_t chunk = end - off;
        if (chunk > FS_BLOCK_SIZE - boff)
            chunk = FS_BLOCK_SIZE - boff;
        memcpy(blkbuf + boff, data + (off - start), chunk);
        if (ext2_wr(p, blkbuf) < 0)
            return -1;
        off += chunk;
    }

    /* re-read: ext2_map may have added direct/indirect blocks */
    if (ext2_rd_inode(node, &di) < 0)
        return -1;
    di.size = end;
    di.blocks = (end + 511) / 512;
    di.mtime = di.ctime = ext2_now();
    if (ext2_wr_inode(node, &di) < 0)
        return -1;
    return ext2_flush();
}

/* Reentrancy guard: a kernel message printed from the write path (e.g.
 * a write-verify failure) is routed through console_write -> fs_append
 * while this function is already writing. Without the guard that would
 * recurse without bound. The nested call is simply dropped. */
static int in_write;

int fs_write_file(int node, const char *data, int len, int append)
{
    if (in_write)
        return -1;
    in_write = 1;
    int rc = fs_write_body(node, data, len, append);
    in_write = 0;
    return rc;
}

int fs_append(int node, const char *data, int len)
{
    return fs_write_file(node, data, len, 1);
}

static int ext2_read_at(int ino, uint32_t off0, char *buf, int max)
{
    if (!fs_ready || max <= 0)
        return -1;
    if (fs_type(ino) != FS_TYPE_FILE)
        return -1;
    if (!node_perm(ino, FS_PERM_R))
        return -1;
    ext2_inode_t di;
    if (ext2_rd_inode(ino, &di) < 0)
        return -1;
    if (off0 >= di.size)
        return 0;
    int n = (int)(di.size - off0);
    if (n > max)
        n = max;

    int done = 0;
    uint32_t off = off0;
    while (done < n) {
        uint32_t lbn = off / FS_BLOCK_SIZE;
        uint32_t p;
        if (ext2_map(ino, lbn, 0, &p) < 0 || !p)
            break;
        if (ext2_rd(p, blkbuf) < 0)
            break;
        uint32_t boff = off % FS_BLOCK_SIZE;
        uint32_t chunk = (uint32_t)(n - done);
        if (chunk > FS_BLOCK_SIZE - boff)
            chunk = FS_BLOCK_SIZE - boff;
        memcpy(buf + done, blkbuf + boff, chunk);
        done += chunk;
        off += chunk;
    }
    return done;
}

int fs_read_file(int node, char *buf, int maxlen)
{
    return ext2_read_at(node, 0, buf, maxlen);
}

int fs_read_at(int node, uint32_t offset, char *buf, int maxlen)
{
    return ext2_read_at(node, offset, buf, maxlen);
}

int fs_copy(int src, int dst_parent, const char *newname)
{
    if (!fs_ready || fs_type(src) != FS_TYPE_FILE)
        return -1;
    int dst = fs_create_file(dst_parent, newname);
    if (dst < 0)
        return -1;

    ext2_inode_t di;
    if (ext2_rd_inode(src, &di) < 0)
        return -1;
    uint32_t total = di.size;

    static char cbuf[4096] __attribute__((aligned(16)));
    for (uint32_t off = 0; off < total; ) {
        int n = ext2_read_at(src, off, cbuf, (int)sizeof(cbuf));
        if (n <= 0)
            break;
        if (fs_write_file(dst, cbuf, n, off > 0) < 0)
            return -1;
        off += (uint32_t)n;
    }
    return 0;
}

int fs_move(int src_parent, const char *srcname, int dst_parent,
            const char *newname)
{
    if (!fs_ready || !fs_name_valid(newname))
        return -1;
    if (fs_type(src_parent) != FS_TYPE_DIR ||
        fs_type(dst_parent) != FS_TYPE_DIR)
        return -1;
    if (!perm_write_dir(src_parent) || !perm_write_dir(dst_parent))
        return -1;
    if (src_parent == dst_parent && strcmp(srcname, newname) == 0)
        return 0;

    int src = ext2_dir_find(src_parent, srcname);
    if (src < 0)
        return -1;
    if (ext2_dir_find(dst_parent, newname) >= 0)
        return -1;

    if (ext2_dir_del(src_parent, srcname) < 0)
        return -1;
    if (ext2_dir_add(dst_parent, (uint32_t)src, newname) < 0)
        return -1;

    if (fs_type(src) == FS_TYPE_DIR) {
        /* fix up the moved directory's ".." and the link counts */
        ext2_dir_set_dotdot(src, dst_parent);
        ext2_inode_t pd;
        if (ext2_rd_inode(src_parent, &pd) == 0) {
            pd.links--;
            ext2_wr_inode(src_parent, &pd);
        }
        ext2_inode_t nd;
        if (ext2_rd_inode(dst_parent, &nd) == 0) {
            nd.links++;
            ext2_wr_inode(dst_parent, &nd);
        }
    }
    ext2_flush();
    return 0;
}

int fs_remove(int node)
{
    if (!fs_ready)
        return -1;
    if (node <= 0 || node > INODES_TOTAL || node == FS_ROOT_INO)
        return -1;

    int isdir = (fs_type(node) == FS_TYPE_DIR);
    if (isdir && !ext2_dir_is_empty(node))
        return -1;

    /* capture the name before the directory entry goes away */
    const char *nm = fs_name(node);
    if (!nm[0] || nm[0] == '?')
        return -1;
    int par = fs_parent(node);
    if (par < 0)
        return -1;
    if (!perm_write_dir(par))
        return -1;
    char name[FS_MAX_NAME];
    strcpy(name, nm);

    if (ext2_dir_del(par, name) < 0)
        return -1;

    if (isdir) {
        uint32_t p;
        if (ext2_map(node, 0, 0, &p) == 0 && p)
            ext2_free_block(p);
        ext2_inode_t pd;
        if (ext2_rd_inode(par, &pd) == 0) {
            pd.links--;
            ext2_wr_inode(par, &pd);
        }
        if (gd.used_dirs_count > 0)
            gd.used_dirs_count--;
        gd_dirty = 1;
    } else {
        ext2_free_data(node, (uint32_t)fs_size(node));
    }

    ext2_inode_t di;
    if (ext2_rd_inode(node, &di) < 0)
        return -1;
    di.links--;
    di.dtime = ext2_now();
    if (di.links <= 0) {
        ext2_free_inode((uint32_t)node);
        memset(&di, 0, sizeof(di));
        di.dtime = ext2_now();
    }
    ext2_wr_inode(node, &di);
    ext2_flush();
    return 0;
}

/* ---- ownership / permissions ---- */

int fs_uid(int node)
{
    ext2_inode_t di;
    if (!fs_ready || ext2_rd_inode(node, &di) < 0)
        return -1;
    return (int)di.uid;
}

int fs_gid(int node)
{
    ext2_inode_t di;
    if (!fs_ready || ext2_rd_inode(node, &di) < 0)
        return -1;
    return (int)di.gid;
}

int fs_set_mode(int node, uint16_t mode)
{
    if (!fs_ready)
        return -1;
    ext2_inode_t di;
    if (ext2_rd_inode(node, &di) < 0)
        return -1;
    /* root, or the file's own owner, may chmod */
    if (auth_current_uid() != 0 && (int)di.uid != auth_current_uid())
        return -1;
    di.mode = (uint16_t)((di.mode & ~07777u) | (mode & 07777u));
    if (ext2_wr_inode(node, &di) < 0)
        return -1;
    return ext2_flush();
}

int fs_set_owner(int node, int uid, int gid)
{
    if (!fs_ready || auth_current_uid() != 0)
        return -1;
    ext2_inode_t di;
    if (ext2_rd_inode(node, &di) < 0)
        return -1;
    di.uid = (uint16_t)uid;
    di.gid = (uint16_t)gid;
    if (ext2_wr_inode(node, &di) < 0)
        return -1;
    return ext2_flush();
}

/* ---- statistics ---- */

int fs_blocks_used(void)
{
    if (!fs_ready)
        return 0;
    return (int)(FS_TOTAL_BLOCKS - sb.free_blocks_count);
}

int fs_blocks_total(void)
{
    return (int)FS_TOTAL_BLOCKS;
}

int fs_blocks_free(void)
{
    if (!fs_ready)
        return 0;
    return (int)sb.free_blocks_count;
}

int fs_inodes_used(void)
{
    if (!fs_ready)
        return 0;
    return (int)(INODES_TOTAL - sb.free_inodes_count);
}

int fs_inodes_total(void)
{
    return (int)INODES_TOTAL;
}

int fs_phys_block(int node, int lblock)
{
    if (!fs_ready || node <= 0 || lblock < 0)
        return -1;
    uint32_t p;
    if (ext2_map(node, (uint32_t)lblock, 0, &p) < 0)
        return -1;
    return (int)p;
}

/* ---- timestamps ---- */

static uint32_t ext2_now(void)
{
    int y, mo, d, h, mi, s;
    if (rtc_read(&y, &mo, &d, &h, &mi, &s))
        return 0;
    /* days since 1970-01-01 (Howard Hinnant's civil algorithm) */
    int yy = y - (mo <= 2);
    int era = (yy >= 0 ? yy : yy - 399) / 400;
    int yoe = yy - era * 400;
    int doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    long days = (long)era * 146097 + doe - 719468;
    return (uint32_t)(days * 86400L + h * 3600L + mi * 60L + s);
}

/* ---- format ---- */

void fs_format(void)
{
    /* The whole region is rewritten from scratch: drop every cached
     * block so no stale entry can survive the format. */
    cache_clear();
    memset(block_bmap, 0, sizeof(block_bmap));
    memset(inode_bmap, 0, sizeof(inode_bmap));
    sb_dirty = gd_dirty = bmap_dirty = imap_dirty = 0;

    memset(&sb, 0, sizeof(sb));
    sb.inodes_count = INODES_TOTAL;
    sb.blocks_count = FS_TOTAL_BLOCKS;
    sb.free_blocks_count = FS_TOTAL_BLOCKS;
    sb.free_inodes_count = INODES_TOTAL;
    sb.first_data_block = 1;
    sb.log_block_size = 0;              /* 1024-byte blocks */
    sb.log_frag_size = 0;
    sb.blocks_per_group = FS_TOTAL_BLOCKS;
    sb.frags_per_group = FS_TOTAL_BLOCKS;
    sb.inodes_per_group = INODES_TOTAL;
    sb.mnt_count = 0;
    sb.max_mnt_count = 20;
    sb.magic = EXT2_MAGIC;
    sb.state = 1;                       /* cleanly unmounted */
    sb.errors = 1;                      /* continue on error */
    sb.checkinterval = 0;
    sb.creator_os = 0;                  /* Linux */
    sb.rev_level = 0;
    sb.first_ino = FIRST_INO;
    sb.inode_size = INODE_SIZE;
    strcpy(sb.volume_name, "QWNIX");

    memset(&gd, 0, sizeof(gd));
    gd.block_bitmap = BLK_BBMAP;
    gd.inode_bitmap = BLK_IBMAP;
    gd.inode_table = BLK_ITAB;

    /* zero the metadata blocks: inode table, bitmaps, GDT, superblock.
     * Every write is verified by reading the block back and comparing
     * - a silent write failure (or bit rot) would otherwise leave a
     * corrupted filesystem that every later operation trips over. */
    int fmt_ok = 1;
    static uint8_t verify[FS_BLOCK_SIZE] __attribute__((aligned(1024)));
    memset(scratch, 0, FS_BLOCK_SIZE);
    for (uint32_t b = BLK_ITAB; b < BLK_ITAB + INODE_TABLE_BLOCKS; b++) {
        if (ext2_wr(b, scratch) ||
            ext2_rd(b, verify) || memcmp(verify, scratch, FS_BLOCK_SIZE))
            fmt_ok = 0;
    }
    if (ext2_wr(BLK_IBMAP, scratch) ||
        ext2_rd(BLK_IBMAP, verify) || memcmp(verify, scratch, FS_BLOCK_SIZE))
        fmt_ok = 0;
    if (ext2_wr(BLK_BBMAP, scratch) ||
        ext2_rd(BLK_BBMAP, verify) || memcmp(verify, scratch, FS_BLOCK_SIZE))
        fmt_ok = 0;
    memcpy(scratch, &gd, sizeof(gd));
    if (ext2_wr(BLK_GDT, scratch) ||
        ext2_rd(BLK_GDT, verify) || memcmp(verify, scratch, sizeof(gd)))
        fmt_ok = 0;
    memcpy(scratch, &sb, sizeof(sb));
    if (ext2_wr(BLK_SUPER, scratch) ||
        ext2_rd(BLK_SUPER, verify) || memcmp(verify, scratch, sizeof(sb)))
        fmt_ok = 0;

    /* root inode (2) with its single data block holding "." / ".." */
    ib_set(FS_ROOT_INO);
    sb.free_inodes_count--;
    gd.free_inodes_count--;
    bb_set(BLK_DATA0);
    sb.free_blocks_count--;
    gd.free_blocks_count--;

    ext2_inode_t di;
    memset(&di, 0, sizeof(di));
    di.mode = (uint16_t)(S_IFDIR | 0755);
    di.links = 2;
    di.size = FS_BLOCK_SIZE;
    di.blocks = FS_BLOCK_SIZE / 512;
    di.block[0] = BLK_DATA0;
    uint32_t t = ext2_now();
    di.atime = di.ctime = di.mtime = t;

    memset(blkbuf, 0, FS_BLOCK_SIZE);
    ext2_dirent_t *de = (ext2_dirent_t *)blkbuf;
    de->inode = FS_ROOT_INO;
    de->rec_len = 12;
    de->name_len = 1;
    blkbuf[8] = '.';
    de = (ext2_dirent_t *)(blkbuf + 12);
    de->inode = FS_ROOT_INO;
    de->rec_len = (uint16_t)(FS_BLOCK_SIZE - 12);
    de->name_len = 2;
    memcpy(blkbuf + 20, "..", 2);
    if (ext2_wr(BLK_DATA0, blkbuf) ||
        ext2_rd(BLK_DATA0, verify) || memcmp(verify, blkbuf, FS_BLOCK_SIZE))
        fmt_ok = 0;
    if (ext2_wr_inode(FS_ROOT_INO, &di))
        fmt_ok = 0;

    /* seed the default tree through the normal APIs - those require
     * the filesystem to be marked ready, and the metadata above is
     * already fully on disk by now */
    fs_ready = 1;
    int bin = fs_mkdir(FS_ROOT_INO, "bin");
    int etc = fs_mkdir(FS_ROOT_INO, "etc");
    int home = fs_mkdir(FS_ROOT_INO, "home");
    int tmp = fs_mkdir(FS_ROOT_INO, "tmp");
    int scripts = fs_mkdir(FS_ROOT_INO, "scripts");
    (void)tmp;

    /* Seed the embedded userspace programs (ELF32, built from user/)
     * into /bin so the shell can run them as ring-3 executables. */
    if (bin > 0)
        user_seed_bin(bin);

    /* Multiuser: default accounts and home directories. /home/user is
     * owned by the demo user (uid 1000) so they can create files there;
     * /etc/passwd lists root and user. */
    if (home > 0) {
        int uhome = fs_mkdir(home, "user");
        if (uhome > 0)
            fs_set_owner(uhome, 1000, 1000);
    }
    fs_mkdir(FS_ROOT_INO, "root");
    if (etc > 0)
        auth_seed_passwd(etc);

    if (etc > 0) {
        static const char motd[] =
            "Welcome to Qwnix!\n"
            "A tiny unix-like operating system in C.\n";
        int f = fs_create_file(etc, "motd");
        if (f > 0)
            fs_write_file(f, motd, (int)sizeof(motd) - 1, 0);
    }
    if (home > 0) {
        static const char readme[] =
            "This is your home directory.\n"
            "Files you create here survive reboots.\n";
        int f = fs_create_file(home, "readme.txt");
        if (f > 0)
            fs_write_file(f, readme, (int)sizeof(readme) - 1, 0);
    }
    if (scripts > 0) {
        static const char hello[] =
            "#!/bin/sh\n"
            "echo \"Hello from a program stored in the filesystem!\"\n"
            "echo script-ran > /tmp/scripted.txt\n"
            "uname\n";
        int f = fs_create_file(scripts, "hello.sh");
        if (f > 0) {
            fs_write_file(f, hello, (int)sizeof(hello) - 1, 0);
            fs_set_mode(f, 0755);        /* executable script */
        }
    }

    ext2_flush();
    fs_ready = 1;

    /* Final consistency check: the superblock must read back exactly,
     * and the seeded tree must resolve. Catches a format that silently
     * wrote corrupt metadata. */
    if (ext2_rd(BLK_SUPER, verify) || memcmp(verify, &sb, sizeof(sb))) {
        kprintf("fs: format verification FAILED (superblock)\n");
        fs_ready = 0;
        return;
    }
    if (bin < 0 || etc < 0 || home < 0 || tmp < 0 || scripts < 0) {
        kprintf("fs: format verification FAILED (seeding)\n");
        fs_ready = 0;
        return;
    }
    if (fmt_ok == 0)
        kprintf("fs: format had write errors - retry recommended\n");
}

/* ---- init ---- */

static int ext2_region_zero(void)
{
    for (uint32_t b = 0; b < FS_TOTAL_BLOCKS; b++) {
        if (ext2_rd(b, scratch))
            return 0;                   /* unreadable: treat as in use */
        for (int i = 0; i < FS_BLOCK_SIZE; i++)
            if (scratch[i])
                return 0;
    }
    return 1;
}

void fs_init(void)
{
    if (disk_init() < 0) {
        kprintf("fs: no disk detected - filesystem disabled\n");
        return;
    }

    /* look for a valid ext2 superblock and structures */
    if (ext2_rd(BLK_SUPER, blkbuf) == 0) {
        memcpy(&sb, blkbuf, sizeof(sb));
        if (sb.magic == EXT2_MAGIC && sb.inode_size == INODE_SIZE &&
            sb.blocks_count > 0 && sb.blocks_count <= FS_TOTAL_BLOCKS &&
            sb.inodes_count == INODES_TOTAL &&
            ext2_rd(BLK_GDT, blkbuf) == 0) {
            memcpy(&gd, blkbuf, sizeof(gd));
            if (gd.block_bitmap == BLK_BBMAP &&
                gd.inode_bitmap == BLK_IBMAP &&
                gd.inode_table == BLK_ITAB &&
                ext2_rd(BLK_BBMAP, blkbuf) == 0) {
                memcpy(block_bmap, blkbuf, sizeof(block_bmap));
                if (ext2_rd(BLK_IBMAP, blkbuf) == 0) {
                    memcpy(inode_bmap, blkbuf, sizeof(inode_bmap));
                    /* Consistency: the superblock's free-block count
                     * must match the number of clear bits in the block
                     * bitmap. A mismatch means the bitmap (or the
                     * superblock) is corrupt - do not trust it. */
                    uint32_t free_bits = 0;
                    for (uint32_t i = 0; i < FS_TOTAL_BLOCKS; i++)
                        if (!bb_test(i))
                            free_bits++;
                    ext2_inode_t di;
                    if (free_bits == sb.free_blocks_count &&
                        ext2_rd_inode(FS_ROOT_INO, &di) == 0 &&
                        (di.mode & S_IFDIR)) {
                        fs_ready = 1;
                        return;
                    }
                }
            }
        }
    }

    /* No valid ext2 here. Auto-format only when the whole region is
     * empty - never overwrite existing data (for example a real hard
     * disk partition that happens to start at this LBA). */
    if (ext2_region_zero()) {
        kprintf("fs: empty disk region - formatting ext2\n");
        fs_format();
        return;
    }

    kprintf("fs: warning: non-ext2 data at LBA %u - leaving it alone.\n",
            FS_BASE_LBA);
    kprintf("fs: run 'format' to build an ext2 filesystem here.\n");
}