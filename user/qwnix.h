#ifndef QWNIX_H
#define QWNIX_H

/* Qwnix userspace interface: int 0x81 syscall ABI.
 *
 * NB: the syscall vector is 0x81, not 0x80 - Intel reserves 0x80 for the
 * double-fault exception, and QEMU's TCG decodes int 0x80 as a far call
 * that corrupts the stack before the gate is dispatched (see include/proc.h).
 *
 * Mirrors include/proc.h (the kernel side). Programs are freestanding
 * static ELF32 executables linked at USER_AREA_BASE (0x100000) by
 * user/linker.ld; the kernel loader places segments at their link-time
 * addresses and enters the program at its ELF entry with ESP pointing
 * at argc (see user/start.asm).
 *
 * ABI: EAX = number, args in EBX/ECX/EDX (ESI/EDI reserved), result in
 * EAX (negative = -errno). The kernel stub restores every register
 * except EAX, so no clobber handling is needed here. */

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

/* stat().type values (mirror include/fs.h) */
#define FS_TYPE_FREE  0
#define FS_TYPE_DIR   1
#define FS_TYPE_FILE  2

typedef struct {
    int type;
    int size;
    unsigned mode;
    unsigned uid;
    unsigned gid;
} stat_t;

static inline int sys_call3(int n, int a, int b, int c)
{
    int ret;
    __asm__ volatile ("int $0x81"
                      : "=a"(ret)
                      : "0"(n), "b"(a), "c"(b), "d"(c));
    return ret;
}

static inline int sys_exit(int status)      { return sys_call3(SYS_EXIT, status, 0, 0); }
static inline int sys_read(int fd, char *b, int l)
{ return sys_call3(SYS_READ, fd, (int)(long)b, l); }
static inline int sys_write(int fd, const char *b, int l)
{ return sys_call3(SYS_WRITE, fd, (int)(long)b, l); }
static inline int sys_open(const char *p, int flags)
{ return sys_call3(SYS_OPEN, (int)(long)p, flags, 0); }
static inline int sys_close(int fd)         { return sys_call3(SYS_CLOSE, fd, 0, 0); }
static inline int sys_mkdir(const char *p)  { return sys_call3(SYS_MKDIR, (int)(long)p, 0, 0); }
static inline int sys_unlink(const char *p) { return sys_call3(SYS_UNLINK, (int)(long)p, 0, 0); }
static inline int sys_rename(const char *o, const char *n)
{ return sys_call3(SYS_RENAME, (int)(long)o, (int)(long)n, 0); }
static inline int sys_opendir(const char *p)
{ return sys_call3(SYS_OPENDIR, (int)(long)p, 0, 0); }
/* sys_readdir(fd, buf, len): buf[0] = type (FS_TYPE_FREE/DIR/FILE),
 * buf[1..] = NUL-terminated name. Returns 1 + name length, or 0 at end.
 * For the name only, use buf + 1. */
static inline int sys_readdir(int fd, char *b, int l)
{ return sys_call3(SYS_READDIR, fd, (int)(long)b, l); }
static inline int sys_stat(const char *p, stat_t *st)
{ return sys_call3(SYS_STAT, (int)(long)p, (int)(long)st, 0); }
static inline int sys_date(char *b, int l)
{ return sys_call3(SYS_DATE, (int)(long)b, l, 0); }
static inline int sys_rmdir(const char *p)
{ return sys_call3(SYS_RMDIR, (int)(long)p, 0, 0); }
static inline int sys_fsstat(int *buf)
{ return sys_call3(SYS_FSSTAT, 0, (int)(long)buf, 0); }
static inline int sys_chmod(const char *p, unsigned mode)
{ return sys_call3(SYS_CHMOD, (int)(long)p, (int)mode, 0); }
static inline int sys_chown(const char *p, unsigned uid, unsigned gid)
{ return sys_call3(SYS_CHOWN, (int)(long)p, (int)uid, (int)gid); }
/* fork(): clone this process - returns the child's pid here, 0 in the
 * child. wait(pid): the child's exit status; blocks until the child
 * exits (status 124 on the ~8 s timeout). -ECHILD if pid never existed.
 * The child inherits the fd table and cwd (both kernel-global).
 * exec(path, argv): load the program at path into this process -
 * replaces the code, stack and registers, keeps the pid and the fd
 * table. argv is a NULL-terminated array of argument strings (argv[0]
 * is by convention the program name); the kernel copies it onto the
 * new stack before the old image is overwritten. Never returns on
 * success. */
static inline int sys_fork(void)    { return sys_call3(SYS_FORK, 0, 0, 0); }
static inline int sys_wait(int pid) { return sys_call3(SYS_WAIT, pid, 0, 0); }
static inline int sys_exec(const char *path, char **argv)
{ return sys_call3(SYS_EXEC, (int)(long)path, (int)(long)argv, 0); }
/* getenv(name, buf, len): copy the value of an environment variable
 * (set by the shell's `set` builtin) into buf, NUL-terminated and
 * truncated to len-1 bytes; returns the value's full length, or
 * -ENOENT if the name is not set. */
static inline int sys_getenv(const char *name, char *buf, int len)
{ return sys_call3(SYS_GETENV, (int)(long)name, (int)(long)buf, len); }

#endif /* QWNIX_H */