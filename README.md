# Qwnix

A tiny unix-like operating system written in C for 32-bit x86, booted as a
**raw disk image** (two-stage boot, no bootloader needed). Includes a VGA
text console, PS/2 keyboard driver, a **real ext2 filesystem that survives
reboots** — on USB sticks, IDE/SATA disks and QEMU images alike — a shell
with unix-style tools, a full-screen text editor, and the ability to run
programs stored inside the filesystem.

## Features

- **Bootable disk image** — `qwnix.img` boots directly with
  `qemu-system-i386 -hda qwnix.img`, or from a **USB stick** or
  IDE/SATA disk in legacy BIOS mode; a stage-1 + stage-2 boot loader
  (NASM, ~2 KiB total) loads the kernel from the image itself
- **Persistent storage** — a real **ext2** filesystem (rev 0, 1024-byte
  blocks — mountable on any Linux host) lives at LBA 2048, and every
  change is written through immediately, so files survive `reboot` and
  power cycles. Disk access goes through the BIOS's own int 13h LBA
  services (EDD) on the drive the machine booted from — which reaches
  USB sticks and SATA disks in legacy/CSM boot — with an ATA PIO driver
  as a fallback for boot methods without BIOS disk services
- **VGA text console** (80x25) with scrolling, plus serial-port (COM1) output mirror
- **PS/2 keyboard driver** — scancode set 1, shift + caps-lock handling
- **Full-screen text editor** (`edit`) — arrows, Enter, Backspace, Ctrl-S save, Ctrl-Q/Esc quit
- **Shell** with quoting, `>` / `>>` redirection, and a `PATH`-style program search
- **Programs in the filesystem** — text files are executable as shell scripts
- **Headless self-test** — `selftest.img` exercises the whole OS (25 tests,
  including raw-disk persistence checks) and prints PASS/FAIL over serial

## Building

Requirements: `nasm`, `qemu-system-i386`, and Python on PATH, plus a C
compiler: either `i686-elf-gcc` or `zig` (the build scripts pick whichever
works).

### Windows

```bat
build.bat
```

Produces:
- `qwnix.img` — the bootable OS disk image (8 MiB)
- `selftest.img` — automated test image

### Linux / WSL

```sh
make            # builds both images
make run        # boot qwnix.img in QEMU
make test       # run the headless self-test
```

### Compiler notes

- The build scripts prefer `i686-elf-gcc`. If it is an incomplete
  installation (missing its `cc1` backend), they fall back to
  `zig cc -target x86-freestanding`.
- The kernel is compiled with `-march=i486 -mno-sse` on purpose: QEMU's
  default i386 CPU is a 486, which has neither SSE nor the `pause`
  instruction. Keep it that way unless you always pass an explicit
  `-cpu` to QEMU.

## Running

```sh
qemu-system-i386 -hda qwnix.img
```

That's it — the image is a complete bootable disk. To keep your changes
across QEMU restarts, just use the same image file again; everything you
save is on it.

The same image boots from real hardware: write it to a USB stick (e.g.
`dd if=qwnix.img of=/dev/sdX bs=1M` on Linux, or Rufus on Windows) and
boot the machine in legacy/CSM mode. The kernel then uses the BIOS's own
LBA services for the drive it booted from, so persistence works on USB
exactly as it does on IDE/SATA or in QEMU.

To also see the serial output (useful for debugging):

```sh
qemu-system-i386 -hda qwnix.img -serial file:serial.log
```

Self-test (prints PASS/FAIL lines and halts):

```sh
qemu-system-i386 -display none -serial stdio -hda selftest.img
```

## Disk layout

The image is 8 MiB of raw sectors (512 bytes each):

| LBA         | Contents                                         |
|-------------|--------------------------------------------------|
| 0           | stage-1 boot sector (loads stage 2)              |
| 1-3         | stage-2 loader (loads kernel, enters pmode)      |
| 4-1023      | kernel binary                                    |
| 1024-2047   | unused gap (kept clear so the FS region is fixed)|
| 2048-16383  | **ext2 filesystem** (7 MiB, 1024-byte blocks)    |

On first boot the kernel picks a disk backend — BIOS int 13h LBA
services on the boot drive (probed with a real extended read and a
scratch-sector write round-trip), falling back to CHS, then to ATA —
detects the empty filesystem region, and formats it: the default tree
(`/bin`, `/etc`, `/home`, `/tmp`, `/scripts` with a welcome message and
an example script). After that the disk contents are authoritative:
every boot mounts the ext2 region, and every create/write/delete is
written through immediately (data, metadata and superblock, each write
verified by reading it back), so changes survive reboots and power
cycles.

The filesystem region is standard ext2, so you can inspect it on a
Linux host:

```sh
sudo mount -o loop,offset=$((2048*512)) qwnix.img /mnt
```

or from any OS without root, using the bundled inspector:

```sh
python tools/ext2_inspect.py qwnix.img
```

## Shell commands

| Command          | Description                                  |
|------------------|----------------------------------------------|
| `help`           | list built-in commands                       |
| `ls [path]`      | list directory (column layout)               |
| `cd [path]`      | change directory (`..`, `.`, absolute paths) |
| `pwd`            | print working directory                      |
| `cat FILE...`    | print file contents                          |
| `edit FILE`      | full-screen text editor                      |
| `echo TEXT...`   | print text (supports `>` and `>>`)           |
| `mkdir DIR...`   | create directories                           |
| `rmdir DIR...`   | remove empty directories                     |
| `touch FILE...`  | create empty files                           |
| `rm FILE...`     | remove files                                 |
| `cp SRC DEST`    | copy files                                   |
| `mv SRC DEST`    | move / rename                                |
| `wc FILE...`     | count lines, words, characters               |
| `grep PAT FILE`  | print lines matching a pattern               |
| `head [-n N] F`  | print the first lines of a file              |
| `tail [-n N] F`  | print the last lines of a file               |
| `date`           | print date/time from the RTC clock           |
| `df`             | report filesystem space used                 |
| `format`         | rebuild the filesystem (**erases everything**)|
| `uname`          | print system name                            |
| `clear`          | clear the screen                             |
| `reboot`         | reboot the machine                           |
| `exit`           | halt the system                              |

### Redirection and quotes

```
/> echo hello > /tmp/greet.txt
/> echo world >> /tmp/greet.txt
/> cat /tmp/greet.txt
/> echo "quoted argument"
```

### The editor

```
/> edit /tmp/notes.txt
```

Full-screen editor: type to insert, **arrows** move the cursor (left/right
within a line, up/down across lines), **Enter** splits/inserts new lines,
**Backspace** deletes, **Ctrl-S** saves (the file appears on disk
immediately), **Ctrl-Q** or **Esc** quits. Quitting with unsaved changes
asks for confirmation.

### Programs in the filesystem

Any text file can be executed as a shell script. Type its path (or bare
name — the shell searches `/bin` then `/scripts`):

```
/> /scripts/hello.sh
```

A script is just lines of shell commands; a leading `#!...` line is
skipped, like a real interpreter shebang. Try writing your own:

```
/> echo "#!/bin/sh" > /tmp/mine.sh
/> echo "uname" >> /tmp/mine.sh
/> echo "ls /" >> /tmp/mine.sh
/> /tmp/mine.sh
```

## Filesystem layout

The filesystem is a minimal **ext2** (rev 0, no journal): 1024-byte
blocks, 128-byte inodes, 256 inodes, 7168 data blocks (7 MiB). Block and
inode bitmaps mean deleted space is reclaimed. Each file can hold up to
268 KiB (12 direct blocks + one single-indirect block); the shell limits
names to 32 characters.

The default tree (rebuilt by `format`, otherwise loaded from disk):

```
/            root
/bin         programs live here (searched by the shell)
/etc         motd
/home        readme.txt
/tmp         scratch space
/scripts     hello.sh (example program)
```

## Source layout

```
boot/boot1.asm     stage-1 boot sector (NASM, loads stage 2 via int 13h)
boot/boot2.asm     stage-2 loader (loads kernel, GDT, protected mode)
linker.ld          links the kernel at 0x10000
tools/mkimage.py   assembles the bootable disk image
tools/ext2_inspect.py  reads the ext2 region from the host side (tree,
                   inodes, bitmaps) to verify what the guest wrote
include/           headers (types, io, string, console, keyboard, disk,
                   ata, fs, rtc, shell)
kernel/entry.asm   kernel entry: zeroes .bss, sets up stack, calls kmain
kernel/kernel.c    kmain, banner, headless self-test
kernel/console.c   VGA text driver, COM1 serial, kprintf, line input
kernel/keyboard.c  PS/2 scancode decoding
kernel/string.c    freestanding string/memory functions (no libc)
kernel/disk.c      disk backend: BIOS int 13h (EDD LBA reads/writes,
                   CHS fallback) + ATA fallback, probed at boot
kernel/disk_bios.asm  real-mode trampoline for BIOS interrupt calls
kernel/ata.c       ATA/IDE PIO disk driver (LBA28 reads/writes + flush)
kernel/rtc.c       CMOS RTC clock (BCD decode, UIP wait)
kernel/fs.c        ext2 filesystem: superblock, bitmaps, inode table,
                   directory ops, write-through with read-back verify
kernel/editor.c    full-screen text editor
kernel/shell.c     parser, redirection, script execution, PATH search
kernel/tools.c     the built-in unix tools
```

## Known limitations

- No pipes (`|`) or background jobs yet.
- Single-tasking: one shell, no processes/threads.
- No users or permission enforcement (mode bits exist but are ignored).
- Max file size 268 KiB; no large-file or sparse-file support.
- Disk I/O is synchronous and polled: BIOS calls run one transfer at a
  time through a real-mode trampoline, and the ATA driver is PIO-only
  (no IRQs, no DMA).
- The ext2 implementation is minimal: no journaling, no extended
  attributes, and directory lookups scan linearly.