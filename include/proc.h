#ifndef PROC_H
#define PROC_H

#include "types.h"

/* Qwnix process support (Qwnix 0.3): ELF32 loader + int 0x81 syscalls.
 *
 * Programs are static ELF32 executables stored in the filesystem
 * (/bin). The kernel loads them into memory, builds a ring-3 stack
 * with argc/argv, and enters them at their ELF entry via iret.
 * Programs talk to the kernel through int 0x81.
 *
 * Syscall ABI: EAX = number, args in EBX/ECX/EDX/ESI/EDI, return in
 * EAX (negative = -errno):
 *
 *   SYS_EXIT    1   exit(status)        -> never returns
 *   SYS_READ    3   read(fd, buf, len)
 *   SYS_WRITE   4   write(fd, buf, len)
 *   SYS_OPEN    5   open(path, flags)   -> fd or -errno
 *   SYS_CLOSE   6   close(fd)
 *   SYS_MKDIR   8   mkdir(path)
 *   SYS_UNLINK  10  unlink(path)
 *   SYS_RENAME  11  rename(old, new)
 *   SYS_OPENDIR 12  opendir(path)       -> fd or -errno
 *   SYS_READDIR 13  readdir(fd, buf)    -> name length, 0 at end
 *   SYS_STAT    14  stat(path, buf)     -> type/size/mode/uid/gid
 *   SYS_DATE    15  date(buf, buflen)
 *   SYS_RMDIR   16  rmdir(path)         -> remove an empty directory
 *   SYS_FSSTAT  17  fsstat(buf)         -> buf[0..3] = blocks used/total,
 *                                          inodes used/total
 *   SYS_CHMOD   18  chmod(path, mode)   -> root or the file's owner
 *   SYS_CHOWN   19  chown(path, uid, gid) -> root only
 *
 * open flags: O_RDONLY 0, O_WRONLY 1, O_RDWR 2, O_CREAT 0x400,
 * O_APPEND 0x800. Every path syscall enforces the owner/group/other
 * rwx mode bits against the current user (root bypasses); denial is
 * EPERM. */

#define SYS_EXIT     1
#define SYS_READ     3
#define SYS_WRITE    4
#define SYS_OPEN     5
#define SYS_CLOSE    6
#define SYS_MKDIR    8
#define SYS_UNLINK   10
#define SYS_RENAME   11
#define SYS_OPENDIR  12
#define SYS_READDIR  13
#define SYS_STAT     14
#define SYS_DATE     15
#define SYS_RMDIR    16
#define SYS_FSSTAT   17
#define SYS_CHMOD    18
#define SYS_CHOWN    19

/* Interrupt vector used by the ring-3 syscall stub. int 0x80 collides with
 * Intel's reserved 0x80 (double-fault) vector, which QEMU's TCG decodes as
 * a far call that corrupts the stack before dispatching - so syscalls use
 * 0x81 instead (still DPL 3, reachable from ring 3). */
#define SYSCALL_VEC  0x81

#define O_RDONLY  0x0000
#define O_WRONLY  0x0001
#define O_RDWR    0x0002
#define O_CREAT   0x0400
#define O_APPEND  0x0800

#define EPERM     1
#define ENOENT    2
#define EIO       5
#define EBADF     9
#define ENOTDIR   20
#define EISDIR    21
#define EINVAL    22
#define ENFILE    24

/* stat().type values (mirror fs.h) */
#define FS_TYPE_FREE  0
#define FS_TYPE_DIR   1
#define FS_TYPE_FILE  2

/* stat() result buffer: { type, size, mode, uid, gid } */
typedef struct {
    int32_t type;
    int32_t size;
    uint32_t mode;
    uint32_t uid;
    uint32_t gid;
} stat_t;

/* Load the ELF32 program `node` from the filesystem into memory and
 * return its ring-3 entry point, or 0 on failure. Reads headers and
 * segments directly from the filesystem (no whole-file buffer). */
uint32_t proc_load_elf(int node);

/* Kernel stack top, recorded by kernel entry (entry.asm). */
extern uint32_t kernel_stack_top;

/* Address where proc_enter_ring3 stashed the kernel ESP before the
 * iret into ring 3 (set by proc_asm.asm, valid until the program
 * exits). The self-test reads it to prove the CPU really reached
 * ring 3 - if iret faulted, the frame would still be on the stack. */
extern uint32_t proc_return_esp;

/* True when the buffer starts with the ELF magic. */
int proc_is_elf(const char *buf, int len);

/* Run an ELF program loaded at the entry point returned by
 * proc_load_elf(). argc/argv are copied onto the user stack.
 * Returns the program's exit status. */
int proc_run(uint32_t entry, int argc, char **argv);

/* --- startup (called from kmain) --- */
void proc_gdt_init(uint32_t kernel_stack_top);
void proc_idt_init(void);
void proc_fd_init(void);

/* Shell syncs the syscall cwd with its own before running programs. */
void proc_set_cwd(int node);
int  proc_get_cwd(void);

#endif /* PROC_H */