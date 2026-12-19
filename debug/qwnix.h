#ifndef QWNIX_H
#define QWNIX_H

/* Host-side shim of the Qwnix syscall interface, for debugging cc.c and
 * the tool sources on a development machine. NOT part of the OS build -
 * build.bat never sees this directory. The real header is user/qwnix.h;
 * the copies in debug/ pick this one up because a quoted #include
 * searches the including file's directory first. */

#include <stdio.h>
#include <io.h>
#include <fcntl.h>

/* the CRT headers above already define some of these names */
#undef SYS_OPEN
#undef O_RDONLY
#undef O_WRONLY
#undef O_RDWR
#undef O_CREAT
#undef O_APPEND
#undef EPERM
#undef ENOENT
#undef EIO
#undef EBADF
#undef ENOTDIR
#undef EISDIR
#undef EINVAL
#undef ENFILE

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

static inline int sys_write(int fd, const char *b, int l)
{
    if (fd == 1) { fwrite(b, 1, (size_t)l, stdout); fflush(stdout); return l; }
    if (fd == 2) { fwrite(b, 1, (size_t)l, stderr); return l; }
    return _write(fd, b, l);
}

static inline int sys_read(int fd, char *b, int l)
{
    if (fd == 0) return (int)fread(b, 1, (size_t)l, stdin);
    return _read(fd, b, l);
}

static inline int sys_open(const char *p, int flags)
{
    int of = _O_BINARY;
    if (flags & O_WRONLY) {
        of |= _O_WRONLY | _O_CREAT;
        of |= (flags & O_APPEND) ? _O_APPEND : _O_TRUNC;
    }
    return _open(p, of, 0644);
}

static inline int sys_close(int fd)            { return _close(fd); }
static inline int sys_unlink(const char *p)    { return _unlink(p); }
static inline int sys_chmod(const char *p, unsigned mode) { (void)p; (void)mode; return 0; }
static inline int sys_mkdir(const char *p)     { (void)p; return -EINVAL; }
static inline int sys_rename(const char *o, const char *n) { (void)o; (void)n; return -EINVAL; }
static inline int sys_opendir(const char *p)   { (void)p; return -EINVAL; }
static inline int sys_readdir(int fd, char *b, int l) { (void)fd; (void)b; (void)l; return -EINVAL; }
static inline int sys_stat(const char *p, stat_t *st) { (void)p; (void)st; return -EINVAL; }
static inline int sys_date(char *b, int l)     { (void)b; (void)l; return -EINVAL; }
static inline int sys_rmdir(const char *p)     { (void)p; return -EINVAL; }
static inline int sys_fsstat(int *buf)         { (void)buf; return -EINVAL; }
static inline int sys_chown(const char *p, unsigned uid, unsigned gid) { (void)p; (void)uid; (void)gid; return -EINVAL; }

#endif /* QWNIX_H */