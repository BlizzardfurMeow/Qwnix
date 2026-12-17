"""Host-side ext2 inspector for Qwnix disk images.

Usage: python ext2_inspect.py <image> [dir-path]

Reads the ext2 filesystem that Qwnix formats at LBA 2048 (1 MiB in,
1024-byte blocks, 128-byte inodes) and dumps the superblock, bitmaps,
the inode table summary, and the directory tree - so we can verify on
the host that what the guest wrote is really on the image.
"""
import struct
import sys

path = sys.argv[1]
IMG = open(path, "rb").read()

FS_BASE_LBA = 2048
SEC = 512
BS = 1024
SECS_PER_BLOCK = 2
BLK_SUPER = 1
BLK_GDT = 2
BLK_BBMAP = 3
BLK_IBMAP = 4
BLK_ITAB = 5
INODE_SIZE = 128
S_IFDIR = 0x4000
S_IFREG = 0x8000


def fs_block(n):
    lba = FS_BASE_LBA + n * SECS_PER_BLOCK
    return IMG[lba * SEC: lba * SEC + BS]


def rd_inode(i):
    off = FS_BASE_LBA * SEC + BLK_ITAB * BS + (i - 1) * INODE_SIZE
    raw = IMG[off:off + INODE_SIZE]
    if len(raw) < INODE_SIZE:
        return None
    mode, = struct.unpack_from("<H", raw, 0x00)
    size, = struct.unpack_from("<I", raw, 0x04)
    atime, = struct.unpack_from("<I", raw, 0x08)
    ctime, = struct.unpack_from("<I", raw, 0x0C)
    mtime, = struct.unpack_from("<I", raw, 0x10)
    links, = struct.unpack_from("<H", raw, 0x1A)
    nblocks, = struct.unpack_from("<H", raw, 0x1C)
    blocks = struct.unpack_from("<15I", raw, 0x28)   # i_block[15]
    return {"mode": mode, "size": size, "links": links,
            "blocks": nblocks, "blk": blocks,
            "mtime": mtime, "atime": atime, "ctime": ctime}


def kind(mode):
    if mode & S_IFDIR:
        return "dir "
    if mode & S_IFREG:
        return "file"
    return "oth?"


def rd_dirents(ino):
    di = rd_inode(ino)
    if di is None or not (di["mode"] & S_IFDIR):
        return None
    out = []
    total = di["size"]
    off = 0
    while off < total:
        phys = di["blk"][off // BS]
        if phys == 0:
            break
        data = fs_block(phys)
        limit = min(total - off, BS)
        pos = 0
        while pos + 8 <= limit:
            dinode, rlen, nlen, ftype = struct.unpack_from("<IHBB", data, pos)
            if rlen < 8 or rlen > limit - pos:
                out.append(("MALFORMED", rlen, nlen, ftype, data[pos + 8:pos + 8 + nlen]))
                break
            out.append((dinode, rlen, nlen, ftype, data[pos + 8:pos + 8 + nlen]))
            pos += rlen
        off += BS
    return out


def main():
    sb = fs_block(BLK_SUPER)
    magic, = struct.unpack_from("<H", sb, 0x38)
    inodes_count, blocks_count = struct.unpack_from("<II", sb, 0x00)
    free_blocks, free_inodes = struct.unpack_from("<II", sb, 0x0C)
    log_bs, = struct.unpack_from("<I", sb, 0x18)
    print("superblock: magic=0x%04X inodes=%d blocks=%d free_blocks=%d "
          "free_inodes=%d log_block_size=%d" %
          (magic, inodes_count, blocks_count, free_blocks, free_inodes, log_bs))

    bbmap = fs_block(BLK_BBMAP)
    ibmap = fs_block(BLK_IBMAP)

    def bb(b):
        return (bbmap[b >> 3] >> (b & 7)) & 1

    def ib(i):
        return (ibmap[(i - 1) >> 3] >> ((i - 1) & 7)) & 1

    print("inode bitmap (in use):",
          [i for i in range(1, inodes_count + 1) if ib(i)])
    print("block bitmap used count:", sum(bb(b) for b in range(blocks_count)))

    print("\ninode table:")
    for i in range(1, inodes_count + 1):
        di = rd_inode(i)
        if di is None:
            continue
        if di["mode"] == 0 and di["size"] == 0 and di["blocks"] == 0:
            continue
        print("  ino %-3d %s mode=0x%04x size=%-5d links=%d blocks=%d "
              "blk[0..3]=%s used_by_bitmap=%d" %
              (i, kind(di["mode"]), di["mode"], di["size"], di["links"],
               di["blocks"], [di["blk"][j] for j in range(4)], ib(i)))

    # directory tree walk from root
    def walk(ino, depth, prefix):
        ent = rd_dirents(ino)
        if ent is None:
            print("%s<unreadable inode %d>" % (prefix, ino))
            return
        for dinode, rlen, nlen, ftype, name in ent:
            nm = name.decode("ascii", "replace")
            di = rd_inode(dinode)
            tag = "?" if di is None else kind(di["mode"]) + ("(ino %d)" % dinode)
            print("%s%s  -> %s" % (prefix, nm, tag))
            if di and (di["mode"] & S_IFDIR) and nm not in (".", ".."):
                walk(dinode, depth + 1, prefix + "  ")

    print("\ntree:")
    walk(2, 0, "")


if __name__ == "__main__":
    main()