# Qwnix

A tiny unix-like operating system written in C for 32-bit x86, booted as a
**raw disk image** (two-stage boot, no bootloader needed). Includes a VGA
text console, PS/2 keyboard driver, a **real ext2 filesystem that survives
reboots** — on USB sticks, IDE/SATA disks and QEMU images alike — a shell
with unix-style tools, a full-screen text editor, **multiuser support**
(`/etc/passwd`, `su`, per-file ownership), and **standalone ELF32 programs**
running in ring 3 via an `int 0x80` syscall interface.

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
- **Shell** with quoting, `>` / `>>` / `<` redirection, **pipe chaining** (`cmd1 | cmd2`),
  **command history** (↑/↓ arrow keys), **Tab completion** (commands and filenames),
  and a `PATH`-style program search
- **Programs in the filesystem** — text files are executable as shell
  scripts; ELF32 executables run as standalone ring-3 programs with an
  `int 0x80` syscall interface (exit/read/write/open/close/mkdir/unlink/
  rename/opendir/readdir/stat/date/rmdir/fsstat)
- **Multiuser** — `/etc/passwd`, `whoami`/`id`/`users`/`su`, per-file
  ownership with root bypass
- **Headless self-test** — `selftest.img` exercises the whole OS (39 tests,
  including raw-disk persistence checks, hardware cursor regression,
  Tab completion, ring-3 ELF programs, and multiuser ownership) and
  prints PASS/FAIL over serial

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
(`/bin` seeded with the ELF32 tool programs, `/etc` with motd and
passwd, `/home/user` owned by the demo user, `/tmp`, `/scripts` with a
welcome message and an example script). After that the disk contents are
authoritative:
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

Built-ins (need kernel/shell state):

| Command          | Description                                  |
|------------------|----------------------------------------------|
| `help`           | list built-ins and /bin programs             |
| `cd [path]`      | change directory (`..`, `.`, absolute paths) |
| `pwd`            | print working directory                      |
| `edit FILE`      | full-screen text editor                      |
| `format [-y]`    | rebuild the filesystem (**erases everything**)|
| `whoami`         | print the current user                       |
| `id`             | print uid/gid of the current user            |
| `users`          | list accounts from /etc/passwd               |
| `su NAME`        | switch user (then cd to their home)          |
| `clear`          | clear the screen                             |
| `reboot`         | reboot the machine                           |
| `exit`           | halt the system                              |

Standalone ELF32 programs (live in `/bin`, run by name or path):

| Command          | Description                                  |
|------------------|----------------------------------------------|
| `ls [path]`      | list directory (column layout)               |
| `cat FILE...`    | print file contents                          |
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
| `uname`          | print system name                            |

### Redirection, pipes, and quotes

```
/> echo hello > /tmp/greet.txt
/> echo world >> /tmp/greet.txt
/> cat /tmp/greet.txt
/> echo "quoted argument"
/> echo hello | wc
/> grep hello < /tmp/greet.txt
```

**Pipe chaining** (`|`) connects the output of one command to the input of
the next. **Input redirection** (`< file`) feeds a file as stdin to commands
that read from stdin (like `wc`, `grep`, `head`, `tail`).

**Command history**: use **↑** and **↓** arrow keys to browse previously
entered commands. The last 32 commands are kept in memory.

**Tab completion**: press **Tab** to complete the last word on the line —
built-in commands, programs in `/bin`, and names in the current
directory. A unique match is inserted; several matches are listed.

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
/bin         ELF32 programs live here (searched by the shell):
             hello, probe, echo, cat, ls, wc, grep, head, tail,
             mkdir, rmdir, touch, rm, cp, mv, uname, date, df
/etc         motd, passwd (user accounts)
/home        user/ (owned by the demo user, uid 1000)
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
                   directory ops, write-through with read-back verify,
                   per-file ownership checks
kernel/auth.c      /etc/passwd parsing, user switching (whoami/id/su)
kernel/proc.c      ring-3 entry, TSS, ELF32 loader, int 0x80 dispatcher
kernel/proc_asm.asm GDT/TSS setup, IDT, ring-3 iret, int 0x80 stub
kernel/userblobs.asm  embedded ELF images of the /bin programs
kernel/userspace.c blob table + seeding of /bin at format time
kernel/editor.c    full-screen text editor
kernel/shell.c     parser, redirection, script execution, PATH search,
                   tab completion
kernel/tools.c     shell built-ins (cd/pwd/edit/format/identity/misc)
user/              freestanding C sources of the /bin programs
                   (hello, probe, echo, cat, ls, wc, grep, head, tail,
                   mkdir, rmdir, touch, rm, cp, mv, uname, date, df)
user/qwnix.h       userspace syscall ABI (int 0x80 wrappers)
user/start.asm     program entry: argc/argv -> main -> SYS_EXIT
user/linker.ld     links user programs at fixed base 0x100000
```

## Known limitations

- Single-tasking: one shell, no processes/threads (ELF programs run
  one at a time, synchronously).
- Multiuser is minimal: owner-only write checks, no mode-bit
  enforcement, reads unrestricted, `su` without a password.
- Max file size 268 KiB; no large-file or sparse-file support.
- Disk I/O is synchronous and polled: BIOS calls run one transfer at a
  time through a real-mode trampoline, and the ATA driver is PIO-only
  (no IRQs, no DMA).
- The ext2 implementation is minimal: no journaling, no extended
  attributes, and directory lookups scan linearly.
- Pipe chaining (`|`) uses a temp file to bridge output to input; not a
  true streaming pipe.

## Qwnix 0.3: Phase 2 status

The **int 0x81 syscall interface**, the **ELF32 loader**, **multiuser
support**, and **standalone /bin tools** are implemented and verified:

- **Ring-3 execution** (`kernel/proc.c`, `kernel/proc_asm.asm`): ring-3
  segments in the GDT, a TSS for kernel-stack switching, an ELF32
  executable loader that places segments at their link-time addresses
  (fixed base 0x100000, `user/linker.ld`), and a syscall dispatcher
  covering exit/read/write/open/close/mkdir/unlink/rename/opendir/
  readdir/stat/date/rmdir/fsstat. User programs are freestanding C
  (`user/*.c`) compiled with the same toolchain, entered via
  `user/start.asm` with argc/argv on the stack.
- **Multiuser** (`kernel/auth.c`, ownership checks in `kernel/fs.c`):
  `/etc/passwd` (seeded with `root` and `user`), `whoami`/`id`/`users`/
  `su` built-ins, and per-file ownership. Root bypasses checks; other
  users may only write inside directories/files they own. Reads are
  unrestricted and mode bits are not enforced (owner-only model).
- **Tools as standalone ELF programs**: `ls`, `cat`, `echo`, `wc`,
  `grep`, `head`, `tail`, `mkdir`, `rmdir`, `touch`, `rm`, `cp`, `mv`,
  `uname`, `date`, `df` live in `user/`, are compiled to static ELF32
  executables, embedded into the kernel by `kernel/userblobs.asm`, and
  seeded into `/bin` at format time. Only shell-state commands (cd,
  pwd, edit, format, the identity commands, clear/reboot/exit) remain
  built-ins.

**Resolved — IDT loading and the disk path.** Loading the IDT (needed for
the `int 0x81` gate used by ring-3 programs) no longer conflicts with disk
access. The real-mode BIOS trampoline is bypassed in favor of the direct-ATA
backend (`kernel/ata.c`), which covers both image and USB/IDE boots (see the
NOTE in `kernel/disk.c`). Ring-3 execution and the whole /bin tool set are
verified end-to-end.

### Verification

The selftest passes **40/40**, covering ELF ring-3 execution, the syscall
round-trip, multiuser `su`/ownership, write-through persistence, and every
/bin tool. The serial-trace machinery used during bring-up (`trace_printf`,
COM1 markers, `STUB_TRACE`) has been removed, so the build is warning-free
and console output is clean.