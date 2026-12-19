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
 *   SYS_FORK    20  fork()            -> child pid, or 0 in the child
 *   SYS_WAIT    21  wait(pid)         -> child exit status (blocks)
 *   SYS_EXEC    22  exec(path, argv)  -> replace this program; never returns
 *   SYS_GETENV  23  getenv(name, buf, len) -> value length, or -ENOENT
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
#define SYS_FORK     20
#define SYS_WAIT     21
#define SYS_EXEC     22
#define SYS_GETENV   23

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
#define ECHILD    10
#define EAGAIN    11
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

/* Load the ELF32 program `node` from the filesystem into the physical
 * task slot at `dest_phys` and return its ring-3 entry point, or 0 on
 * failure. Reads headers and segments directly from the filesystem
 * (no whole-file buffer). */
uint32_t proc_load_elf(int node, uint32_t dest_phys);

/* Kernel stack top, recorded by kernel entry (entry.asm). */
extern uint32_t kernel_stack_top;

/* Point the TSS's esp0 at a task's kernel stack: the CPU loads it on
 * every ring-3 -> ring-0 transition (syscalls and interrupts from
 * user code). Called by the scheduler before each switch. */
void proc_set_kernel_stack(uint32_t esp0);

/* Syscalls run atomically with respect to preemption: the timer tick
 * checks this and never switches context mid-dispatch. */
extern int in_syscall;

/* True when the buffer starts with the ELF magic. */
int proc_is_elf(const char *buf, int len);

/* --- startup (called from kmain) --- */
void proc_gdt_init(uint32_t kernel_stack_top);
void proc_idt_init(void);
void proc_fd_init(void);

/* Shell syncs the syscall cwd with its own before running programs. */
void proc_set_cwd(int node);
int  proc_get_cwd(void);

/* --- environment table (shell set/unset/env builtins, syscall 23) ---
 * Kernel-global NAME=VALUE table, like the fd table and cwd: every task
 * sees the same variables, so inheritance across fork/exec is automatic.
 * env_set replaces an existing name or appends; a full table is ENFILE.
 * env_get copies the value (NUL-terminated, truncated to len-1 bytes)
 * into buf and returns its length, or -ENOENT. env_list fills buf with
 * "NAME=VALUE\n" lines up to len bytes and returns the byte count. */
#define ENV_MAX      16      /* variable cap */
#define ENV_NAME_MAX 32      /* name limit (with NUL) */
#define ENV_VAL_MAX  96      /* value limit (with NUL) */

int  env_set(const char *name, const char *value);
int  env_unset(const char *name);
int  env_get(const char *name, char *buf, int len);
int  env_count(void);
int  env_list(char *buf, int len);

#endif /* PROC_H */