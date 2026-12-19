# Qwnix

A tiny unix-like operating system written in C for 32-bit x86, booted as a
**raw disk image** (two-stage boot, no bootloader needed). Includes a VGA
text console, PS/2 keyboard driver, a **real ext2 filesystem that survives
reboots** — on USB sticks, IDE/SATA disks and QEMU images alike — a shell
with unix-style tools, a full-screen text editor, **multiuser support**
(`/etc/passwd` with hashed passwords, `su`, owner/group/other mode bits),
**standalone ELF32 programs** running in ring 3 via an `int 0x81` syscall
interface, a **tiny C compiler** (`cc`) that builds ELF32 programs
inside the OS, **paging with preemptive multitasking** — each program runs
in its own address space, and a hardware timer preempts and round-robins
concurrent tasks — and a **C library** (heap allocation, formatted
output, string helpers) linked into every program in `/bin`. Programs
can also **fork child processes** and wait for them (`sys_fork`/
`sys_wait`).

## Features

- **Bootable disk image** — `qwnix.img` boots directly with
  `qemu-system-i386 -hda qwnix.img`, or from a **USB stick** or
  IDE/SATA disk in legacy BIOS mode; a stage-1 + stage-2 boot loader
  (NASM, ~2 KiB total) loads the kernel from the image itself
- **Persistent storage** — a real **ext2** filesystem (rev 0, 1024-byte
  blocks — mountable on any Linux host) lives at LBA 2048, and every
  change is written through immediately, so files survive `reboot` and
  power cycles. A 32-block LRU **disk cache** in the filesystem layer
  serves repeated reads from RAM. Disk access goes through the BIOS's
  own int 13h LBA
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
  `int 0x81` syscall interface (exit/read/write/open/close/mkdir/unlink/
  rename/opendir/readdir/stat/date/rmdir/fsstat/chmod/chown/fork/wait/
  exec/getenv)
- **Tiny C compiler** — `cc -o OUT SRC` compiles C source to a standalone
  ELF32 executable inside the OS (recursion, arrays, pointers, loops,
  compound assignment, structs, `unsigned`, `sys_*` builtins, and calls
  into the embedded C library)
- **C library** (`user/libc.c`) — linked into every `/bin` program:
  `malloc`/`free`/`calloc` over a 64 KiB per-program heap, `printf`/
  `sprintf` (`%d` `%u` `%x` `%c` `%s` `%%`), and the string/memory subset
  (`strlen`, `strcpy`, `strncpy`, `strcmp`, `strncmp`, `strcat`, `strdup`,
  `strchr`, `memcpy`, `memset`). `printf` writes to fd 1, so shell
  redirection and pipes apply to it
- **Paging + preemptive multitasking** — the kernel enables paging at
  boot; every user program runs in its own page directory (a private
  512 KiB address space + 16 KiB stack), and a ~60 Hz timer interrupt
  preempts and round-robins up to 4 concurrent tasks. Foreground commands
  run as preemptable tasks; background commands (`cmd &`) run
  concurrently and are reaped by `wait`. A faulting program is killed
  without taking the shell down.
- **Headless self-test** — `selftest.img` exercises the whole OS (**127
  tests**, including raw-disk persistence checks, hardware cursor
  regression, Tab completion, ring-3 ELF programs, streaming pipes,
  text utilities, permission enforcement, double-indirect large files,
  the C compiler end-to-end, preemptive multitasking with background
  jobs, paging isolation, fault containment, fork/wait/exec, environment
  variables, shell scripting (arguments, `test`, arithmetic, control
  flow), and C library runtime verification) and prints PASS/FAIL
  over serial
- **Multiuser** — `/etc/passwd` with hashed passwords, `whoami`/`id`/
  `users`/`su` (password verified), owner/group/other rwx mode bits
  enforced on every path operation, `chmod`/`chown` tools, root bypass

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
cycles. Reads pass through a 32-block fully associative LRU cache in
the filesystem layer, so repeated access to the same inode, directory
or file blocks is served from RAM without touching the disk.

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
| `su NAME`        | switch user (asks for the password)          |
| `jobs`           | list running tasks                           |
| `wait`           | block until all tasks finish                 |
| `set NAME=VALUE` | set an environment variable (bare `set` lists)|
| `unset NAME`     | remove an environment variable               |
| `env`            | list environment variables                   |
| `test EXPR`      | check conditions (for scripts; `[` identical)|
| `clear`          | clear the screen                             |
| `reboot`         | reboot the machine                           |
| `exit`           | halt the system                              |

Standalone ELF32 programs (live in `/bin`, run by name or path):

| Command          | Description                                  |
|------------------|----------------------------------------------|
| `ls [-l] [path]` | list directory (column layout, or `-l` long) |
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
| `sort [F...]`    | sort lines (stdin or files, concatenated)    |
| `uniq [F...]`    | filter out repeated adjacent lines           |
| `tr S1 [S2 [F...]]` | translate/delete characters (`\n \t \r \\`) |
| `rev [F...]`     | reverse each line character by character     |
| `seq ...`        | print a number sequence (`LAST`, `F L`, `F I L`) |
| `cmp F1 F2`      | compare two files byte by byte               |
| `tee FILE...`    | copy stdin to stdout and to each file        |
| `find DIR`       | recursively list everything under a directory |
| `date`           | print date/time from the RTC clock           |
| `df`             | report filesystem space used                 |
| `uname`          | print system name                            |
| `chmod MODE F...`| change permission bits (root or owner)       |
| `chown UID:GID F`| change owner/group (root only)               |
| `cc -o OUT SRC`  | compile C source to an ELF32 executable      |
| `libctest`       | C library runtime self-test (`LIBC OK`, exit 0) |
| `forktest`       | fork/wait diagnostic (runs during the self-test) |
| `exectest`       | exec diagnostic (runs during the self-test) |
| `envtest`        | environment diagnostic (runs during the self-test) |

### Users and permissions

The system is multiuser. `/etc/passwd` holds `name:uid:gid:home:passwordhash`
lines (the password is an FNV-1a hash — a simplification, not real
cryptography); the file is seeded mode `0600`, so only root can read it.
Default accounts: `root`/`root` and `user`/`user`.

Every file and directory carries owner/group/other `rwx` mode bits, and
they are enforced on every operation against the current user:

- **root** (uid 0) bypasses every check.
- Others are bound by the mode bits: owner bits for the owner, group
  bits for members of the group, other bits for everyone else.
- Creating/removing entries in a directory needs `w|x` on it; running a
  program or script needs its `x` bit; reading needs `r`; writing needs
  `w`; traversing a directory needs `x`.
- New files are owned by their creator (`0644`), new directories `0755`.
- `chmod MODE FILE...` works for root or the file's owner; `chown
  UID:GID FILE...` is root-only. `su` verifies the password before
  switching — for every user, including root.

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
that read from stdin (`cat`, `sort`, `uniq`, `tr`, `rev`, `tee` — and any
command run with no file arguments).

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

### Scripting

Scripts get the usual shell conveniences:

- **Arguments** — `$0` is the script's name, `$1`..`$9` its arguments,
  `$#` the count, `$@` all of them; `$?` is the last command's exit
  status.
- **Variables** — `NAME=VALUE` assigns a global environment variable
  (the same table `set`/`unset`/`env` use); `$NAME` expands it. Single
  quotes keep text literal, double quotes expand.
- **Conditions** — `test EXPR` / `[ EXPR ]`: `-f -d -e FILE`, `-z -n STR`,
  `A = B`, `A != B`, and `A -eq -ne -lt -le -gt -ge B`. Exit status 0 is
  true, 1 is false.
- **Arithmetic** — `$((expr))` with `+ - * / %` and parentheses.
- **Control flow**:

```
if test -f /tmp/mine.sh; then
  echo "it exists"
else
  echo "missing"
fi

n=0
while test $n -lt 3; do
  n=$((n+1))
done

for w in x y z; do
  echo "$w"
done
```

Blocks nest, `'; then'` / `'; do'` may be a lone next line, and a script's
exit status is its last command's (or the failing branch's status).

## Filesystem layout

The filesystem is a minimal **ext2** (rev 0, no journal): 1024-byte
blocks, 128-byte inodes, 256 inodes, 7168 data blocks (7 MiB). Block and
inode bitmaps mean deleted space is reclaimed. Files use 12 direct
blocks, a single-indirect block and a double-indirect block, so the
practical per-file limit is the free space in the 7 MiB region; the
shell limits names to 32 characters. A 32-block fully associative LRU
cache (`kernel/fs.c`) sits in front of all block I/O: repeated reads of
the same block are served from RAM, while every write still goes to the
disk immediately and is verified by a raw read-back.

The default tree (rebuilt by `format`, otherwise loaded from disk):

```
/            root
/bin         ELF32 programs live here (searched by the shell):
             hello, probe, echo, cat, ls, wc, grep, head, tail,
             sort, uniq, tr, rev, seq, cmp, tee, find, forktest, exectest,
             envtest, mkdir, rmdir, touch, rm, cp, mv, uname, date, df,
             chmod, chown, cc, libctest
/etc         motd, passwd (user accounts, mode 0600)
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
                   ata, fs, rtc, shell, proc, mm, sched)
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
                   32-block LRU block cache, owner/group/other mode-bit
                   enforcement, single + double-indirect block mapping
kernel/auth.c      /etc/passwd parsing (hashed passwords), user
                   switching (whoami/id/su), FNV-1a password hashing
kernel/proc.c      ring-3 entry, TSS, ELF32 loader, int 0x81 dispatcher
kernel/proc_asm.asm GDT/TSS setup, IDT, ring-3 iret, int 0x81 stub,
                   IRQ0 timer stub, scheduler resume, exception stubs
kernel/mm.c        static 32-bit paging: kernel + per-task page
                   directories, CR3 switch on task change
kernel/mm.h        paging layout constants (slot/stack sizes, vbases)
kernel/sched.c     preemptive scheduler: timer tick, round-robin, task
                   spawn/wait/reap, exception -> task kill
kernel/userblobs.asm  embedded ELF images of the /bin programs
kernel/userspace.c blob table + seeding of /bin at format time
kernel/editor.c    full-screen text editor
kernel/shell.c     parser, redirection, script execution, PATH search,
                   tab completion
kernel/tools.c     shell built-ins (cd/pwd/edit/format/identity/misc)
user/              freestanding C sources of the /bin programs
                   (hello, probe, echo, cat, ls, wc, grep, head, tail,
                   sort, uniq, tr, rev, seq, cmp, tee, find, forktest, exectest,
                   envtest, mkdir, rmdir, touch, rm, cp, mv, uname, date, df,
                   chmod, chown, cc)
                   cc.c is the tiny C compiler (~2100 lines): lexer,
                   recursive-descent parser, direct x86 codegen
                   libc.c / libc.h are the C library (heap, printf/
                   sprintf, strings); libctest.c is its runtime test
user/qwnix.h       userspace syscall ABI (int 0x81 wrappers)
user/start.asm     program entry: argc/argv -> main -> SYS_EXIT
user/linker.ld     links user programs at fixed base 0x100000
```

## Known limitations

- Multitasking is preemptive round-robin over at most 4 concurrent tasks
  (plus the shell). `fork` exists (`sys_fork`/`sys_wait`) but copies the
  whole 512 KiB slot plus 16 KiB stack on every fork (no copy-on-write),
  there is no shared memory between tasks, and `exec` (`sys_exec`) replaces
  the calling task's program in-place (the pid, kernel stack, slot and fd
  table survive). The child shares the parent's fd table and cwd (both
  kernel-global, so a child close affects the parent), and `wait` accepts
  any pid, not just children. A task blocked reading stdin stalls every
  context until input arrives, and console output from two tasks can
  interleave mid-write.
- Passwords use a non-cryptographic FNV-1a hash; there is no password
  change command and no group database beyond the single gid per user.
- No sparse-file support; the per-file limit is the free space in the
  7 MiB filesystem region.
- Disk I/O is synchronous and polled: BIOS calls run one transfer at a
  time through a real-mode trampoline, and the ATA driver is PIO-only
  (no IRQs, no DMA).
- The ext2 implementation is minimal: no journaling, no extended
  attributes, and directory lookups scan linearly. The disk cache is
  read-oriented: writes are always written through to the disk (no
  write-back deferral), which trades write latency for crash safety.
- Pipes are in-kernel fixed-size FIFOs (no flow-control backpressure
  beyond the buffer filling up); the buffer size, not the disk, bounds
  how much a producer can write before the consumer reads.
- The C compiler (`cc`) covers a useful subset of C: `int`/`char` types,
  `unsigned` (affects comparisons, `>>`, and zero-extension of char
  loads; `/` and `%` remain signed), functions with parameters and
  recursion, arrays, pointers (including `char *` string walks), structs
  with value semantics and `.` member access, arithmetic/relational/
  logical operators, compound assignment, `if`/`while`/`for`/`do-while`/
  `break`/`continue`/`return`, the ternary, `++`/`--`, string literals,
  the `sys_*` syscall builtins, and libc calls. No unions, no enums or
  typedefs, no `long`/`short`/floats, no struct pointers (`->`), no
  function pointers, and no global initializers beyond zero. Compiled
  programs link at a fixed base (0x100000) and use the same `int 0x81`
  ABI as hand-written ELF programs. **Programs compiled by `cc` now embed
  the C library** (fixed-base blob at 0x160000) and can call `printf`,
  `malloc`, `strlen`, `strcpy`, `strcmp`, `strstr`, and other libc
  functions directly; calls with two or more arguments emit a runtime
  stack-pair swap so the arguments land in cdecl order.
- The C library is a subset: `printf`/`sprintf` support `%d` `%u` `%x`
  `%c` `%s` `%%` only — no field widths or precision; the heap is a
  fixed 64 KiB static array per program (no `brk`/`mmap`, forward-only
  coalescing); there is no stdio buffering, no `scanf`/`fopen`, and no
  `errno`.

## Qwnix 0.3: Phase 2 status

The **int 0x81 syscall interface**, the **ELF32 loader**, **multiuser
support**, **standalone /bin tools**, and the **tiny C compiler** are
implemented and verified:

- **Ring-3 execution** (`kernel/proc.c`, `kernel/proc_asm.asm`): ring-3
  segments in the GDT, a TSS for kernel-stack switching, an ELF32
  executable loader that places segments at their link-time addresses
  (fixed base 0x100000, `user/linker.ld`), and a syscall dispatcher
  covering exit/read/write/open/close/mkdir/unlink/rename/opendir/
  readdir/stat/date/rmdir/fsstat/chmod/chown. User programs are freestanding C
  (`user/*.c`) compiled with the same toolchain, entered via
  `user/start.asm` with argc/argv on the stack.
- **Multiuser + permissions** (`kernel/auth.c`, mode-bit checks in
  `kernel/fs.c`): `/etc/passwd` with hashed passwords (seeded with
  `root`/`root` and `user`/`user`, file mode `0600`), `whoami`/`id`/
  `users`/`su` built-ins (`su` verifies the password before switching),
  and owner/group/other `rwx` enforcement on every path operation:
  directory `w|x` to create/remove entries, `x` to run programs and
  scripts, `r` to read, `w` to write, `x` to traverse. Root bypasses
  everything; `chmod` (root or owner) and `chown` (root only) are
  exposed as syscalls 18/19 and `/bin` tools.
- **Tools as standalone ELF programs**: `ls` (with `-l`), `cat`, `echo`,
  `wc`, `grep`, `head`, `tail`, `sort`, `uniq`, `tr`, `rev`, `seq`,
  `cmp`, `tee`, `find`, `forktest`, `mkdir`, `rmdir`, `touch`, `rm`, `cp`, `mv`,
  `uname`, `date`, `df`, `chmod`, `chown` live in `user/`, are compiled
  to static ELF32 executables, embedded into the kernel by
  `kernel/userblobs.asm`, and seeded into `/bin` at format time (mode
  `0755`). Only shell-state commands (cd, pwd, edit, format, the
  identity commands, clear/reboot/exit) remain built-ins.
- **Streaming pipes** (`kernel/pipe.c`): `cmd1 | cmd2 | ...` runs each
  stage through an in-kernel FIFO — no temp files. Each stage's stdout
  feeds the next stage's stdin, and `<`/`>` redirection still applies
  per segment.
- **Large files** (`kernel/fs.c`): ext2 block mapping gained double-
  indirect blocks (12 direct + 256 single-indirect + 256x256
  double-indirect), so a file's limit is the free space in the 7 MiB
  region rather than the old 268 KiB cap. The self-test writes a
  300 KiB file, reads its tail back, and removes it.
- **Tiny C compiler** (`user/cc.c`): `cc -o OUT SRC` compiles C source to
  a standalone ELF32 executable inside the OS. The implementation is a
  precedence-climbing parser (no AST) with direct x86 codegen
  (no intermediate representation) that emits a complete ELF32 image and
  writes it to the filesystem. It supports `int`/`char` types, function
  definitions with recursion and parameters, local arrays and pointers
  (`char *` string walks included), arithmetic/relational/logical
  operators, compound assignment (`+=` etc.), the ternary, `++`/`--`,
  `if`/`while`/`for`/`do-while`/`break`/`continue`/`return`, string
  literals, and all 20 `sys_*` syscall builtins (`sys_exit`/`sys_read`/
  `sys_write`/`sys_open`/`sys_close`/`sys_mkdir`/`sys_unlink`/
  `sys_rename`/`sys_opendir`/`sys_readdir`/`sys_stat`/`sys_date`/
  `sys_rmdir`/`sys_fsstat`/`sys_chmod`/`sys_chown`/`sys_fork`/
  `sys_wait`/`sys_exec`/`sys_getenv`). The self-test
  compiles a program exercising recursion,
  arrays, pointers, compound assignment, `break`/`continue`, `do-while`
  and pointer walks, runs it in ring 3, and verifies the exact output
  (`abcde\n172\n42\n`); a second test confirms `cc` rejects a syntax
  error and leaves no output file.

**Resolved — IDT loading and the disk path.** Loading the IDT (needed for
the `int 0x81` gate used by ring-3 programs) no longer conflicts with disk
access. The real-mode BIOS trampoline is bypassed in favor of the direct-ATA
backend (`kernel/ata.c`), which covers both image and USB/IDE boots (see the
NOTE in `kernel/disk.c`). Ring-3 execution and the whole /bin tool set are
verified end-to-end.

### Verification

The selftest passes **127/127**, covering ELF ring-3 execution, the syscall
round-trip, streaming pipes, the text utilities (`sort`, `uniq`, `tr`,
`rev`, `seq`, `cmp`, `tee`, `find` — file arguments and pipe/stdin paths),
password-verified `su`, owner/group/other
permission enforcement (including exec-bit checks and read/write/
traversal denials), double-indirect large files (a 300 KiB file written,
read back past the old 268 KiB cap, and removed with space reclaimed),
write-through persistence, every /bin tool, and the tiny C compiler —
`cc` compiles a non-trivial test program (recursion, arrays, pointers,
compound assignment, `break`/`continue`, `do-while`, pointer walks) into
an ELF32 executable, runs it in ring 3, and checks the exact output; a
second test confirms `cc` rejects a syntax error without producing an
output file. Two further tests compile programs using structs with
multi-argument libc calls (`sprintf`, `strcmp`, `strncmp`, `strcat`,
`strlen`) and `unsigned` semantics (unsigned comparisons, logical `>>`,
zero-extending char loads), running each and checking the exact output.
Disk-cache coverage: a written file is read back through the cache
(hit counters prove the read never touched the disk), a 40-block file
churns the 32-slot cache and the earlier file still reloads correctly
from disk afterwards (miss counters prove the eviction happened), and
an overwrite is immediately visible through the cache.
Multitasking coverage: timer ticks advance under load, two
background spin programs run concurrently and are reaped by `wait`, the
shell stays responsive throughout, and a NULL-deref program is killed
with 'exception 14' while the shell survives and the next command runs.
Process-model coverage: `forktest` forks a child that exits with status
7, the parent's blocking `wait` receives that status, the child's memory
changes stay private, and waiting on a pid that never existed fails with
ECHLD. `exectest` forks a child that execs itself with new argv, the
exec'd program sees argc==2 and writes a marker, the parent's `wait`
receives the exit status, and the parent's own argc is still 1.
Environment coverage: the shell sets a variable with `set`, `envtest`
reads it through `sys_getenv` and prints it (captured by `>`
redirection), `unset` removes it (the program prints `missing`), `env`
lists the table, and setting the same name again replaces the value.
Shell scripting coverage: `$0`/`$1`/`$#` argument expansion, `NAME=VALUE`
assignments, `$NAME` and `$?` expansion, `test`/`[ ... ]` conditions and
`$(( ))` arithmetic are each checked, and an end-to-end script runs
`if`/`else`/`fi`, a counted `while` loop and a `for` word list, producing
the exact expected output.
C library coverage: `libctest` runs in ring 3 exercising heap
alloc/free/reuse, calloc zeroing, oversized-allocation failure, the
string subset and sprintf/printf formatting; the self-test runs it as a
task and checks its exit status, its redirected output ending in
`LIBC OK`, and printf's stdout formatting.
The serial-trace machinery used during bring-up
(`trace_printf`, COM1 markers, `STUB_TRACE`) has been removed, so the
build is warning-free and console output is clean.

## Qwnix 0.4: paging and preemptive multitasking

Qwnix 0.4 adds **paging** and **preemptive multitasking** on top of the
0.3 syscall/ELF/multiuser base. Verified by the self-test and an
interactive boot that runs commands through the keyboard.

- **Paging** (`kernel/mm.c`, `kernel/mm.h`): the kernel enables paging once
  at boot. The kernel page directory identity-maps the low 4 MB and the
  physical task pool (16..20 MB), both supervisor-only, so ring-3 code
  cannot touch kernel memory (any attempt faults with #PF). Each user task
  gets its own page directory: identity 0..1 MB (supervisor) plus its
  private 512 KiB program slot mapped at virtual 0x00100000 and a 16 KiB
  stack at 0x00C00000, both user-accessible. Switching tasks is a CR3
  load; the virtual layout matches the old flat layout, so programs need
  no relinking.
- **Preemptive multitasking** (`kernel/sched.c`, `kernel/proc_asm.asm`):
  a ~60 Hz PIT timer (IRQ0, vector 0x20) preempts the running context. The
  PIC is fully re-initialized at boot (ICW1..ICW4, master vector base
  0x20) — the bootloader only masks interrupts, leaving the vector base at
  its reset default, which would map IRQ0 onto the double-fault vector. A
  single save/restore mechanism covers user tasks (ring-3 iret frames), the
  shell (ring-0 frames), and first runs (a synthesized frame); the
  scheduler round-robins over runnable tasks plus the shell. Foreground
  commands run as tasks (`task_spawn` + `sched_wait` inside dispatch, so
  redirection stays active), and background commands (`&`) run
  concurrently and are reaped by `wait`.
- **Fault containment**: a faulting user program (or a bad pointer
  dereferenced mid-syscall) is killed by `exc_handler` with exit code 139
  ("segfault: ... took exception 14 ... - task killed") while the shell
  survives and the next command runs. Kernel-side faults halt.
- **Syscall atomicity**: `in_syscall` makes syscalls atomic with respect
  to preemption — the tick never switches context mid-dispatch, since the
  fd table and filesystem state are shared.

- **Process model** (`kernel/sched.c`, `kernel/proc.c`, syscall 20/21/22/23):
  `sys_fork()` clones the calling task into a fresh slot — the whole
  512 KiB program slot plus 16 KiB stack are copied, the child's register
  frame is built from the parent's saved GPRs with EAX = 0, and the child
  resumes at the instruction after `int 0x81`. The parent receives the
  child's pid; the child sees 0. `sys_wait(pid)` parks the caller (state
  `TS_WAITING`) until the child exits — `task_retire` writes the exit
  status into the waiter's saved EAX slot and wakes it — or until the
  ~8 s timeout returns 124. Waiting on a pid that never existed (or
  oneself) fails with ECHILD. `sys_exec(path, argv)` replaces the calling
  task's program in-place: the ELF is loaded into the same slot, argc/argv
  are laid out on the task's stack pages, and a fresh first-run frame
  resumes at the ELF entry. The pid, kernel stack, slot and fd table
  survive exec (real unix semantics). The child inherits the global fd
  table and cwd; there is no copy-on-write and no shared memory yet. The
  stub passes a pointer to the saved GPR block as a seventh argument so
  fork can clone it and wait can park on it. Environment variables
  (syscall 23) live in the same kernel-global model: the shell's
  `set`/`unset`/`env` builtins mutate one `NAME=VALUE` table that every
  task sees, so fork/exec inheritance is automatic; programs read it
  with `sys_getenv(name, buf, len)`.

Known scheduler limitations: a task blocked reading stdin stalls every
context until input arrives; console output from two tasks can interleave
mid-write; at most 4 concurrent tasks (MAX_TASKS).

## Qwnix 0.4: a real C library

Qwnix 0.4 also adds a **C library** (`user/libc.c`, `user/libc.h`) linked
into every program in `/bin` — all 33 programs, including `libctest`,
the library's own runtime self-test.

- **Heap** — `malloc`/`free`/`calloc` over a fixed 64 KiB static array in
  the program's own address space (the Qwnix ABI has no `brk`/`mmap`, so
  each program owns its heap inside its task slot). First-fit allocation
  with an 8-byte block header, sizes rounded to multiples of 8 (every
  returned pointer is 8-byte aligned), block splitting when the remainder
  fits a new block, and forward coalescing on free. Requests larger than
  the heap return NULL rather than faulting.
- **Formatted output** — `printf` and `sprintf` share one formatter
  (`%d`, `%u`, `%x`, `%c`, `%s`, `%%`; no widths/precision). `printf`
  writes to fd 1, so shell redirection and pipes apply to it; `sprintf`
  writes to a caller-sized buffer and returns the length.
- **Strings/memory** — `strlen`, `strcpy`, `strncpy` (copy, then NUL-pad
  up to `n`), `strcmp`, `strncmp`, `strcat`, `strdup`, `strchr`,
  `memcpy`, `memset` under the standard names.
- **Verification** — `libctest` (seeded into `/bin`) exercises all of the
  above and prints `LIBC OK` / exits 0 when every check passes; the
  self-test runs it as a ring-3 task and checks the exit status and the
  redirected output. Selftest: **127/127**.

`cc`-compiled programs now embed the C library: cc emits a two-segment ELF
with the user code at 0x100000 and a fixed-base libc blob at 0x160000
(3247 file-backed bytes + 65553-byte .bss tail). Libc calls (`printf`,
`malloc`, `strlen`, `strcpy`, `strcmp`, `strstr`, etc.) resolve to absolute
addresses via the embedded function table; calls with two or more arguments
emit a runtime stack-pair swap so cdecl arg1 ends up deepest. The /bin tools
(`cat`, `echo`, `wc`, `ls`, `head`, `tail`, `grep`) now use libc functions
instead of the ulib helpers where applicable. `cc` also grew structs (value
semantics, `.` member access, unsigned struct fields) and `unsigned`
semantics (unsigned condition codes for `<` `>` `<=` `>=`, logical `>>`,
zero-extending char loads); `/` `%` and function returns remain signed.