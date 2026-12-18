#ifndef FS_H
#define FS_H

#include "types.h"

/* Qwnix filesystem API.
 *
 * The on-disk format is a minimal ext2 (rev 0, no journal) with
 * 1024-byte blocks, so the filesystem region of the disk image can be
 * mounted and checked on a Linux host:
 *
 *     sudo mount -o loop,offset=$((2048*512)) qwnix.img /mnt
 *
 * All functions take and return inode numbers (1-based ext2 inode
 * numbers). The root directory is FS_ROOT_INO (2); node number 0 and
 * any negative value mean "no node". */

#define FS_BASE_LBA       2048u     /* LBA where the ext2 region starts   */
#define FS_BLOCK_SECTORS  2u        /* 512-byte sectors per FS block      */
#define FS_BLOCK_SIZE     1024      /* bytes per FS block (ext2 block)    */
#define FS_TOTAL_BLOCKS   7168u     /* blocks in the FS region (7 MiB)    */
#define FS_ROOT_INO       2         /* root directory inode               */
#define FS_MAX_NAME       32        /* name limit (shell token size)      */

/* 12 direct + 256 single-indirect = 268 blocks = 268 KiB max file */
#define FS_MAX_FILE       (268 * FS_BLOCK_SIZE)

#define FS_TYPE_FREE  0
#define FS_TYPE_DIR   1
#define FS_TYPE_FILE  2

/* --- lifecycle --- */
void fs_init(void);                        /* detect backend, load or format */
void fs_format(void);                      /* rebuild ext2 + default tree    */

/* --- lookup --- */
int  fs_resolve(const char *path, int from);        /* path -> inode, -1 */
int  fs_resolve_parent(const char *path, int from, char *name_out);
int  fs_find_child(int parent, const char *name);
int  fs_parent(int node);
int  fs_type(int node);
int  fs_size(int node);                     /* files only, -1 otherwise */
const char *fs_name(int node);              /* static buffer; "/" for root */
int  fs_count_children(int node);
int  fs_child(int node, int idx);

/* --- mutation --- */
int  fs_create_file(int parent, const char *name);
int  fs_mkdir(int parent, const char *name);
int  fs_write_file(int node, const char *data, int len, int append);
int  fs_append(int node, const char *data, int len);
int  fs_read_file(int node, char *buf, int maxlen);
int  fs_read_at(int node, uint32_t offset, char *buf, int maxlen);
int  fs_copy(int src, int dst_parent, const char *newname);
int  fs_move(int src_parent, const char *srcname,
             int dst_parent, const char *newname);
int  fs_remove(int node);

/* --- ownership / permissions (multiuser) ---
 * Writes are enforced against the current user (auth.h): root (uid 0)
 * may write anywhere; others only inside directories and files they
 * own. New files/directories are owned by the current user. */
int  fs_uid(int node);                      /* owner uid, -1 on error */
int  fs_gid(int node);                      /* owner gid, -1 on error */
int  fs_set_mode(int node, uint16_t mode);  /* root only; permission bits */
int  fs_set_owner(int node, int uid, int gid); /* root only */

/* --- statistics (df) --- */
int  fs_blocks_used(void);
int  fs_blocks_total(void);
int  fs_blocks_free(void);
int  fs_inodes_used(void);
int  fs_inodes_total(void);

/* Physical FS block number (0-based within the ext2 region) holding
 * the logical block `lblock` of `node`. Exposed for the self-test's
 * raw-disk verification; -1 when unmapped. */
int  fs_phys_block(int node, int lblock);

#endif /* FS_H */