#!/usr/bin/env python3
"""Assemble a bootable Qwnix disk image.

Usage: mkimage.py OUTPUT BOOT1 BOOT2 KERNEL [SIZE_MB]

Layout (sectors of 512 bytes) - must match include/fs.h and boot2.asm:
      0        boot sector (stage 1)
      1-3      stage-2 loader
      4-1023   kernel binary (up to 510 KiB)
   2048-...    ext2 filesystem region (1024-byte blocks; 7168 blocks
               = 7 MiB in the default 8 MiB image)

Everything after the kernel is zero. On first boot the kernel finds
no ext2 superblock, sees an all-zero region, and formats it - the
image does not need to contain any filesystem content. After that
the region is a standard ext2 filesystem and can be inspected on a
Linux host with:  mount -o loop,offset=$((2048*512)) image.img /mnt
"""
import sys

SECTOR = 512
DEFAULT_SIZE = 8 * 1024 * 1024


def main():
    if len(sys.argv) < 5:
        sys.exit("usage: mkimage.py OUTPUT BOOT1 BOOT2 KERNEL [SIZE_MB]")

    out, boot1, boot2, kernel = sys.argv[1:5]
    size = int(sys.argv[5]) * 1024 * 1024 if len(sys.argv) > 5 else DEFAULT_SIZE

    def read(path):
        with open(path, "rb") as f:
            return f.read()

    b1, b2, k = read(boot1), read(boot2), read(kernel)

    if len(b1) != SECTOR:
        sys.exit("error: boot1 must be exactly 512 bytes")
    if len(b2) > 3 * SECTOR:
        sys.exit("error: boot2 must fit in 3 sectors (1536 bytes)")
    if len(k) > 1020 * SECTOR:
        sys.exit("error: kernel must fit in 1020 sectors (522240 bytes)")

    img = bytearray(size)
    img[0:SECTOR] = b1
    img[SECTOR:4 * SECTOR] = b2
    img[4 * SECTOR:4 * SECTOR + len(k)] = k

    with open(out, "wb") as f:
        f.write(img)

    print("wrote %s (%d MiB): boot1=%dB boot2=%dB kernel=%dB"
          % (out, size // (1024 * 1024), len(b1), len(b2), len(k)))


if __name__ == "__main__":
    main()