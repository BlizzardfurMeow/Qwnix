/* Qwnix process support: ELF32 loader + int 0x81 syscall interface.
 *
 * Programs are static ELF32 executables loaded from the filesystem.
 * The kernel builds a GDT with ring-3 segments, an IDT with an
 * int 0x81 gate, and a TSS; loads the program into memory above the
 * kernel; copies argc/argv onto a user stack; and enters it via iret.
 *
 * Syscalls (int 0x81): EAX = number, args in EBX..EDI, result in EAX
 * (negative = -errno). See include/proc.h for the ABI.
 *
 * Memory layout (QEMU default 128 MiB, kernel at 0x10000):
 *   0x00100000  user program area (bump allocator)
 *   0x04000000  user stack top / hard limit
 */

#include "proc.h"
#include "console.h"
#include "fs.h"
#include "io.h"
#include "rtc.h"
#include "string.h"
#include "types.h"

/* errno values (small, negative returns from syscalls) */
#define EPERM    1
#define ENOENT   2
#define EBADF    9
#define EIO      5
#define ENOTDIR  20
#define EISDIR   21
#define EINVAL   22
#define ENFILE   24

/* Set by SYS_EXIT; the int 0x81 stub checks it to unwind to the
 * kernel instead of iret-ing back into the program. */
int proc_exited;
int proc_exit_code;

/* Public console input reader (used by the stdin syscall). */
extern int console_getchar_raw_pub(void);

/* Format a non-negative int into a static buffer (decimal). */
static char *int_to_str(int v)
{
    static char b[12];
    int i = 11;
    b[i] = 0;
    if (v == 0) {
        b[--i] = '0';
        return &b[i];
    }
    while (v > 0 && i > 0) {
        b[--i] = (char)('0' + v % 10);
        v /= 10;
    }
    return &b[i];
}

/* ------------------------------------------------------------------ */
/* GDT                                                                 */
/* ------------------------------------------------------------------ */

/* Segment selectors (index * 8), matching boot2.asm's layout for the
 * first three entries so the kernel can reuse them:
 *   0x00 null
 *   0x08 ring-0 32-bit code
 *   0x10 ring-0 32-bit data
 *   0x18 ring-0 16-bit code (real-mode trampoline)
 *   0x20 ring-3 32-bit code
 *   0x28 ring-3 32-bit data
 *   0x30 TSS (16-byte, occupies entries 6-7)
 */
#define SEL_KERNEL_CS 0x08
#define SEL_KERNEL_DS 0x10
#define SEL_USER_CS   0x20
#define SEL_USER_DS   0x28

struct gdt_desc {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t  base_mid;
    uint8_t  access;
    uint8_t  flags_limit;
    uint8_t  base_high;
} __attribute__((packed));

#define GDT_ENTRIES 8
static struct gdt_desc gdt[GDT_ENTRIES];

static inline void lgdt_load(void)
{
    struct { uint16_t limit; uint32_t base; } __attribute__((packed)) p;
    p.limit = (uint16_t)(sizeof(gdt) - 1);
    p.base  = (uint32_t)gdt;
    __asm__ volatile ("lgdt %0" : : "m"(p));
}

static void gdt_set(int idx, uint32_t base, uint32_t limit,
                    uint8_t access, uint8_t flags)
{
    gdt[idx].limit_low   = (uint16_t)(limit & 0xFFFF);
    gdt[idx].base_low    = (uint16_t)(base & 0xFFFF);
    gdt[idx].base_mid    = (uint8_t)((base >> 16) & 0xFF);
    gdt[idx].access      = access;
    gdt[idx].flags_limit = (uint8_t)(((limit >> 16) & 0x0F) | flags);
    gdt[idx].base_high   = (uint8_t)((base >> 24) & 0xFF);
}

void proc_gdt_init(uint32_t kernel_stack_top)
{
    (void)kernel_stack_top;   /* reserved: the TSS uses a dedicated
                               * interrupt stack (see below) */
    memset(gdt, 0, sizeof(gdt));

    /* 0x08: ring-0 32-bit code, base 0, limit 4 GiB */
    gdt_set(1, 0, 0xFFFFF, 0x9A, 0xC0);
    /* 0x10: ring-0 32-bit data */
    gdt_set(2, 0, 0xFFFFF, 0x92, 0xC0);
    /* 0x18: ring-0 16-bit code (trampoline, D=0) */
    gdt_set(3, 0, 0xFFFF, 0x9A, 0x00);
    /* 0x20: ring-3 32-bit code, DPL3 */
    gdt_set(4, 0, 0xFFFFF, 0xFA, 0xC0);
    /* 0x28: ring-3 32-bit data, DPL3 */
    gdt_set(5, 0, 0xFFFFF, 0xF2, 0xC0);

    /* 0x30: TSS descriptor. Standard 104-byte 32-bit TSS layout: the CPU
     * reads the I/O-map base at offset 100 on every privilege change, so
     * the segment limit must cover it (limit = 103). No I/O bitmap is used
     * (user programs do no port I/O), so iomap_base = 0 marks "no map".
     * Type 0x89 = present, DPL0, 32-bit available TSS. */
    static struct {
        uint32_t link;        /* 0: unused (no task chaining) */
        uint32_t esp0;        /* 4: kernel stack pointer */
        uint32_t ss0;         /* 8: kernel stack segment */
        uint32_t esp1, ss1;   /* 12, 16: unused */
        uint32_t esp2, ss2;   /* 20, 24: unused */
        uint32_t cr3;         /* 28 */
        uint32_t eip;         /* 32 */
        uint32_t eflags;      /* 36 */
        uint32_t eax;         /* 40 */
        uint32_t ecx;         /* 44 */
        uint32_t edx;         /* 48 */
        uint32_t ebx;         /* 52 */
        uint32_t esp;         /* 56 */
        uint32_t ebp;         /* 60 */
        uint32_t esi;         /* 64 */
        uint32_t edi;         /* 68 */
        uint16_t es, cs, ss, ds, fs, gs;  /* 72..81 */
        uint16_t ldt;         /* 82 */
        uint16_t reserved;    /* 84: must be zero */
        uint16_t reserved2;   /* 86 */
        uint16_t reserved3;   /* 88 */
        uint16_t reserved4;   /* 90 */
        uint16_t reserved5;   /* 92 */
        uint16_t reserved6;   /* 94 */
        uint16_t reserved7;   /* 96 */
        uint16_t reserved8;   /* 98 */
        uint32_t iomap_base;  /* 100: I/O bitmap offset; 0 = no bitmap */
    } __attribute__((packed)) tss_data;

    /* The CPU pushes SS/ESP/EFLAGS/CS/EIP onto the kernel stack (from TSS
     * esp0/ss0) on EVERY ring-3 -> ring-0 transition, and the syscall stub
     * pushes 12 more registers below that. If esp0 pointed at the live
     * kernel stack top, those writes clobber the live frames (kmain's
     * return address and proc_enter_ring3's saved EBP/return address),
     * corrupting the stack on return. A dedicated interrupt stack keeps
     * all transition writes isolated from the live kernel stack.
     * The stub's 12 pushes + dispatch frame need well under 1 KiB; 8 KiB
     * is ample, and .bss still ends below the 0xA0000 ISA hole. */
    static uint8_t irq_stack[8192] __attribute__((aligned(16)));

    memset(&tss_data, 0, sizeof(tss_data));
    tss_data.esp0  = (uint32_t)(irq_stack + sizeof(irq_stack));
    tss_data.ss0   = SEL_KERNEL_DS;
    /* 0x89 = present, DPL0, type 9 (32-bit available TSS). */
    gdt_set(6, (uint32_t)&tss_data, sizeof(tss_data) - 1, 0x89, 0x00);

    lgdt_load();

    /* Load the task register so ring-3 -> ring-0 transitions (int 0x81,
     * any interrupt from user code) can find the TSS and load the
     * kernel stack (ESP0/SS0) from it. Without LTR the first syscall
     * from ring 3 raises #TS. */
    uint16_t tss_sel = 0x30;
    __asm__ volatile ("mov %0, %%ax\n\tltr %%ax" :: "m"(tss_sel) : "eax");
}

/* ------------------------------------------------------------------ */
/* IDT                                                                 */
/* ------------------------------------------------------------------ */

extern void idt_stub_0x80(void);

int syscall_dispatch(int eax, int ebx, int ecx, int edx,
                     int esi, int edi);

extern uint8_t qwnix_idt[];   /* pre-built IDT from proc_asm.asm */

static inline void lidt_load_static(void)
{
    struct { uint16_t limit; uint32_t base; } __attribute__((packed)) p;
    p.limit = 0x7FF;   /* 256 entries * 8 bytes - 1 */
    p.base  = (uint32_t)qwnix_idt;
    __asm__ volatile ("lidt %0" : : "m"(p));
}

void proc_idt_init(void)
{
    /* Patch the static IDT's syscall gate with the real handler address
     * (idt_stub_0x80 is above 64 KiB, so nasm cannot emit the 16-bit
     * relocation), then load IDTR so ring-3 programs can raise the
     * syscall interrupt. The vector is 0x81, not 0x80: Intel reserves
     * 0x80 for the double-fault exception, and QEMU's TCG decodes
     * int 0x80 as a far call that corrupts the stack. */
    uint32_t handler = (uint32_t)idt_stub_0x80;
    uint8_t *gate = qwnix_idt + SYSCALL_VEC * 8;
    /* 32-bit interrupt gate layout:
     *   [0:2] offset_low, [2:4] selector, [4] zero, [5] flags, [6:8] offset_high */
    gate[0] = (uint8_t)(handler & 0xFF);
    gate[1] = (uint8_t)((handler >> 8) & 0xFF);
    gate[2] = 0x08;                    /* SEL_KERNEL_CS */
    gate[3] = 0x00;
    gate[4] = 0;                       /* zero byte (must be 0) */
    gate[5] = 0x80 | (3 << 5) | 0x0E;  /* present | DPL3 | 32-bit interrupt gate */
    gate[6] = (uint8_t)((handler >> 16) & 0xFF);
    gate[7] = 0;

    lidt_load_static();
}


/* ------------------------------------------------------------------ */
/* File descriptors                                                    */
/* ------------------------------------------------------------------ */

#define MAX_FDS 8

struct fd_entry {
    int node;      /* filesystem node, -1 = closed, < -1 = pseudo */
    int pos;       /* read/write offset */
    int flags;     /* O_* bits */
    int is_dir;    /* opened via opendir */
};

static struct fd_entry fds[MAX_FDS];
static int cur_cwd_node = FS_ROOT_INO;

static int fd_alloc(void)
{
    for (int i = 3; i < MAX_FDS; i++)
        if (fds[i].node < 0)
            return i;
    return -1;
}

void proc_fd_init(void)
{
    for (int i = 0; i < MAX_FDS; i++) {
        fds[i].node = -1;
        fds[i].pos = 0;
        fds[i].flags = 0;
        fds[i].is_dir = 0;
    }
    /* 0/1/2 are pseudo-fds backed by the console */
    fds[0].node = -2;   /* stdin: console input */
    fds[1].node = -3;   /* stdout: console output */
    fds[2].node = -4;   /* stderr: console output */
}

void proc_set_cwd(int node)
{
    cur_cwd_node = node;
}

int proc_get_cwd(void)
{
    return cur_cwd_node;
}

static int syscall_resolve(const char *path)
{
    return fs_resolve(path, cur_cwd_node);
}

/* ------------------------------------------------------------------ */
/* Syscall implementations                                             */
/* ------------------------------------------------------------------ */

static int sys_exit(int status)
{
    proc_exit_code = status;
    proc_exited = 1;
    return 0;
}

static int sys_write(int fd, const char *buf, int len)
{
    if (fd == 1 || fd == 2) {
        console_write(buf, len);
        return len;
    }
    if (fd < 3 || fd >= MAX_FDS || fds[fd].node < 0)
        return -EBADF;
    if (fds[fd].is_dir)
        return -EINVAL;

    int node = fds[fd].node;
    fs_append(node, buf, len);
    fds[fd].pos += len;
    return len;
}

static int sys_read(int fd, char *buf, int len)
{
    if (fd == 0) {
        /* stdin: read from the console input source */
        int n = 0;
        while (n < len) {
            int c = console_getchar_raw_pub();
            if (c < 0)
                break;   /* EOF */
            buf[n++] = (char)c;
        }
        return n;
    }
    if (fd < 3 || fd >= MAX_FDS || fds[fd].node < 0)
        return -EBADF;
    if (fds[fd].is_dir)
        return -EINVAL;

    int node = fds[fd].node;
    int size = fs_size(node);
    if (fds[fd].pos >= size)
        return 0;   /* EOF */
    if (fds[fd].pos + len > size)
        len = size - fds[fd].pos;
    if (len <= 0)
        return 0;

    /* Read at the fd offset straight into the caller's buffer (the
     * kernel shares the flat address space, so user pointers are
     * directly accessible - no staging buffer needed). */
    int n = fs_read_at(node, (uint32_t)fds[fd].pos, buf, len);
    if (n < 0)
        return -EIO;
    fds[fd].pos += n;
    return n;
}

static int sys_open(const char *path, int flags)
{
    int node = syscall_resolve(path);

    if (node < 0) {
        if (!(flags & O_CREAT))
            return -ENOENT;
        char name[FS_MAX_NAME];
        int parent = fs_resolve_parent(path, cur_cwd_node, name);
        if (parent < 0 || !name[0])
            return -ENOENT;
        if (fs_type(parent) != FS_TYPE_DIR)
            return -EINVAL;
        /* creating an entry needs W|X on the parent directory */
        if (!fs_access(parent, FS_PERM_W | FS_PERM_X))
            return -EPERM;
        node = fs_create_file(parent, name);
        if (node < 0)
            return -ENFILE;
    } else {
        if (fs_type(node) == FS_TYPE_DIR)
            return -EISDIR;
        /* mode bits against the current user, per the open flags */
        int perm = (flags & O_RDWR) ? (FS_PERM_R | FS_PERM_W)
                 : (flags & O_WRONLY) ? FS_PERM_W
                 : FS_PERM_R;
        if (!fs_access(node, perm))
            return -EPERM;
    }

    int fd = fd_alloc();
    if (fd < 0)
        return -ENFILE;

    fds[fd].node = node;
    fds[fd].pos = 0;
    fds[fd].flags = flags;
    fds[fd].is_dir = 0;
    return fd;
}

static int sys_close(int fd)
{
    if (fd < 3 || fd >= MAX_FDS)
        return -EBADF;
    fds[fd].node = -1;
    fds[fd].pos = 0;
    fds[fd].flags = 0;
    fds[fd].is_dir = 0;
    return 0;
}

static int sys_mkdir(const char *path)
{
    char name[FS_MAX_NAME];
    int parent = fs_resolve_parent(path, cur_cwd_node, name);
    if (parent < 0 || !name[0])
        return -ENOENT;
    if (fs_type(parent) != FS_TYPE_DIR)
        return -EINVAL;
    if (!fs_access(parent, FS_PERM_W | FS_PERM_X))
        return -EPERM;
    int node = fs_mkdir(parent, name);
    return (node < 0) ? -ENFILE : 0;
}

static int sys_unlink(const char *path)
{
    int node = syscall_resolve(path);
    if (node < 0)
        return -ENOENT;
    if (fs_type(node) == FS_TYPE_DIR)
        return -EISDIR;
    /* removing an entry needs W|X on the parent directory */
    int par = fs_parent(node);
    if (par < 0 || !fs_access(par, FS_PERM_W | FS_PERM_X))
        return -EPERM;
    int rc = fs_remove(node);
    return (rc < 0) ? -EIO : 0;
}

static int sys_rename(const char *old, const char *new)
{
    int onode = syscall_resolve(old);
    if (onode < 0)
        return -ENOENT;

    char name[FS_MAX_NAME];
    int nparent = fs_resolve_parent(new, cur_cwd_node, name);
    if (nparent < 0 || !name[0])
        return -ENOENT;
    if (fs_type(nparent) != FS_TYPE_DIR)
        return -EINVAL;
    if (!fs_access(nparent, FS_PERM_W | FS_PERM_X))
        return -EPERM;

    return (fs_move(fs_parent(onode), fs_name(onode), nparent, name) < 0)
        ? -EIO : 0;
}

static int sys_opendir(const char *path)
{
    int node = syscall_resolve(path);
    if (node < 0)
        return -ENOENT;
    if (fs_type(node) != FS_TYPE_DIR)
        return -ENOTDIR;
    if (!fs_access(node, FS_PERM_R))
        return -EPERM;

    int fd = fd_alloc();
    if (fd < 0)
        return -ENFILE;

    fds[fd].node = node;
    fds[fd].pos = 0;
    fds[fd].is_dir = 1;
    return fd;
}

/* readdir(fd, buf, buflen): fills buf with
 *   buf[0]    = FS_TYPE_FILE (0) or FS_TYPE_DIR (1)
 *   buf[1..]  = NUL-terminated name (truncated to fit buflen - 1 total)
 * Returns total bytes written (1 + name length), or 0 at end of directory.
 * Programs that only want the name can skip buf[0]. */
static int sys_readdir(int fd, char *buf, int buflen)
{
    if (fd < 3 || fd >= MAX_FDS || !fds[fd].is_dir)
        return -EBADF;
    if (buflen < 2)
        return -EINVAL;

    int node = fds[fd].node;
    int count = fs_count_children(node);
    if (fds[fd].pos >= count)
        return 0;   /* end of directory */

    int child = fs_child(node, fds[fd].pos);
    const char *name = fs_name(child);
    buf[0] = (uint8_t)(fs_type(child) == FS_TYPE_DIR ? 1 : 0);

    int nlen = strlen(name);
    if (nlen >= buflen - 1)
        nlen = buflen - 2;
    memcpy(buf + 1, name, nlen);
    buf[1 + nlen] = 0;
    fds[fd].pos++;
    return 1 + nlen;
}

static int sys_stat(const char *path, stat_t *st)
{
    int node = syscall_resolve(path);
    if (node < 0)
        return -ENOENT;
    st->type = fs_type(node);
    st->size = (st->type == FS_TYPE_FILE) ? fs_size(node) : 0;
    int mode = fs_mode(node);
    int u = fs_uid(node), g = fs_gid(node);
    st->mode = (mode >= 0) ? (uint32_t)mode : 0;
    st->uid = (u >= 0) ? (uint32_t)u : 0;
    st->gid = (g >= 0) ? (uint32_t)g : 0;
    return 0;
}

static int sys_chmod(const char *path, int mode)
{
    int node = syscall_resolve(path);
    if (node < 0)
        return -ENOENT;
    if (mode < 0 || mode > 07777)
        return -EINVAL;
    /* root or the file's owner (fs_set_mode enforces) */
    return (fs_set_mode(node, (uint16_t)mode) < 0) ? -EPERM : 0;
}

static int sys_chown(const char *path, int uid, int gid)
{
    int node = syscall_resolve(path);
    if (node < 0)
        return -ENOENT;
    if (uid < 0 || uid > 65535 || gid < 0 || gid > 65535)
        return -EINVAL;
    /* root only (fs_set_owner enforces) */
    return (fs_set_owner(node, uid, gid) < 0) ? -EPERM : 0;
}

static int sys_rmdir(const char *path)
{
    int node = syscall_resolve(path);
    if (node < 0)
        return -ENOENT;
    if (fs_type(node) != FS_TYPE_DIR)
        return -ENOTDIR;
    return (fs_remove(node) < 0) ? -EIO : 0;
}

static int sys_fsstat(int *buf)
{
    buf[0] = fs_blocks_used();
    buf[1] = fs_blocks_total();
    buf[2] = fs_inodes_used();
    buf[3] = fs_inodes_total();
    return 0;
}

static int sys_date(char *buf, int buflen)
{
    int y, mo, d, h, mi, s;
    if (rtc_read(&y, &mo, &d, &h, &mi, &s) != 0)
        return -EIO;

    /* Format: "Mon DD YYYY HH:MM:SS" */
    static const char *months[] = {
        "Jan","Feb","Mar","Apr","May","Jun",
        "Jul","Aug","Sep","Oct","Nov","Dec"
    };
    int n = 0;
    #define PUT(x) do { int l = strlen(x); \
        if (n + l < buflen) { memcpy(buf + n, x, l); n += l; } } while (0)
    PUT(months[(mo >= 1 && mo <= 12) ? mo - 1 : 0]);
    PUT(" ");
    if (d < 10) buf[n++] = '0';
    PUT(int_to_str(d));
    PUT(" ");
    PUT(int_to_str(y));
    PUT(" ");
    if (h < 10) buf[n++] = '0';
    PUT(int_to_str(h));
    PUT(":");
    if (mi < 10) buf[n++] = '0';
    PUT(int_to_str(mi));
    PUT(":");
    if (s < 10) buf[n++] = '0';
    PUT(int_to_str(s));
    if (n < buflen) buf[n] = 0;
    return 0;
}

/* ------------------------------------------------------------------ */
/* Syscall dispatch                                                    */
/* ------------------------------------------------------------------ */

int syscall_dispatch(int eax, int ebx, int ecx, int edx,
                     int esi, int edi)
{
    (void)esi;
    (void)edi;
    switch (eax) {
    case SYS_EXIT:    return sys_exit(ebx);
    case SYS_READ:    return sys_read(ebx, (char *)ecx, edx);
    case SYS_WRITE:   return sys_write(ebx, (char *)ecx, edx);
    case SYS_OPEN:    return sys_open((const char *)ebx, ecx);
    case SYS_CLOSE:   return sys_close(ebx);
    case SYS_MKDIR:   return sys_mkdir((const char *)ebx);
    case SYS_UNLINK:  return sys_unlink((const char *)ebx);
    case SYS_RENAME:  return sys_rename((const char *)ebx, (const char *)ecx);
    case SYS_OPENDIR: return sys_opendir((const char *)ebx);
    case SYS_READDIR: return sys_readdir(ebx, (char *)ecx, edx);
    case SYS_STAT:    return sys_stat((const char *)ebx, (stat_t *)ecx);
    case SYS_DATE:    return sys_date((char *)ebx, ecx);
    case SYS_RMDIR:   return sys_rmdir((const char *)ebx);
    case SYS_FSSTAT:  return sys_fsstat((int *)ecx);
    case SYS_CHMOD:   return sys_chmod((const char *)ebx, ecx);
    case SYS_CHOWN:   return sys_chown((const char *)ebx, ecx, edx);
    default:          return -EINVAL;
    }
}

/* ------------------------------------------------------------------ */
/* ELF32 loader                                                        */
/* ------------------------------------------------------------------ */

#define PT_LOAD 1

#define USER_AREA_BASE   0x00100000u   /* 1 MiB: above kernel + buffers */
#define USER_AREA_LIMIT  0x04000000u   /* 64 MiB hard limit */

/* ELF loader limits. Headers and segments are read straight from the
 * filesystem into small stack buffers / user memory, so the kernel
 * needs no whole-file image buffer (that once pushed .bss - and the
 * kernel stack itself - above 0xA0000, into QEMU's ISA hole). */
#define ELF_MAX_PHDRS    16            /* program-header table cap */
#define ELF_MAX_SEG_SIZE (1024u * 1024u)  /* per-segment sanity cap */

int proc_is_elf(const char *buf, int len)
{
    return len >= 4 &&
           (uint8_t)buf[0] == 0x7F &&
           buf[1] == 'E' &&
           buf[2] == 'L' &&
           buf[3] == 'F';
}

struct elf32_ehdr {
    uint8_t  e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint32_t e_entry;
    uint32_t e_phoff;
    uint32_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} __attribute__((packed));

struct elf32_phdr {
    uint32_t p_type;
    uint32_t p_offset;
    uint32_t p_vaddr;
    uint32_t p_paddr;
    uint32_t p_filesz;
    uint32_t p_memsz;
    uint32_t p_flags;
    uint32_t p_align;
} __attribute__((packed));

uint32_t proc_load_elf(int node)
{
    struct elf32_ehdr eh;
    struct elf32_phdr ph[ELF_MAX_PHDRS];

    if (fs_read_at(node, 0, (char *)&eh, (int)sizeof(eh))
            != (int)sizeof(eh))
        return 0;

    if (eh.e_ident[0] != 0x7F || eh.e_ident[1] != 'E' ||
        eh.e_ident[2] != 'L' || eh.e_ident[3] != 'F')
        return 0;
    if (eh.e_ident[4] != 1)          /* ELFCLASS32 */
        return 0;
    if (eh.e_type != 2)              /* ET_EXEC */
        return 0;
    if (eh.e_machine != 3)           /* EM_386 */
        return 0;
    if (eh.e_phnum == 0 || eh.e_phnum > ELF_MAX_PHDRS ||
        eh.e_phentsize != (uint16_t)sizeof(struct elf32_phdr))
        return 0;

    uint32_t phbytes = (uint32_t)eh.e_phnum * eh.e_phentsize;
    if (fs_read_at(node, eh.e_phoff, (char *)ph, (int)phbytes)
            != (int)phbytes)
        return 0;

    for (int i = 0; i < eh.e_phnum; i++) {
        if (ph[i].p_type != PT_LOAD)
            continue;
        if (ph[i].p_memsz == 0 || ph[i].p_memsz > ELF_MAX_SEG_SIZE)
            return 0;

        /* Place each segment at its LINK-TIME address (p_vaddr), not
         * at a bumped allocation: the program's own absolute references
         * - the entry point, string/data pointers - were baked in at
         * link time and are only valid where the linker put them.
         * Qwnix programs are linked at USER_AREA_BASE by user/linker.ld
         * (ET_EXEC, fixed base), so p_vaddr lands in the user area and
         * runs back-to-back programs simply reuse the same space. */
        uint32_t dest = ph[i].p_vaddr;
        if (dest < USER_AREA_BASE || dest + ph[i].p_memsz > USER_AREA_LIMIT)
            return 0;   /* not linked for the user area */

        if (ph[i].p_filesz > 0) {
            int got = fs_read_at(node, ph[i].p_offset,
                                 (char *)dest, (int)ph[i].p_filesz);
            if (got != (int)ph[i].p_filesz)
                return 0;   /* truncated or unreadable segment */
        }
        if (ph[i].p_memsz > ph[i].p_filesz)
            memset((void *)(dest + ph[i].p_filesz), 0,
                   ph[i].p_memsz - ph[i].p_filesz);
    }

    return eh.e_entry;
}

/* ------------------------------------------------------------------ */
/* Ring-3 entry                                                        */
/* ------------------------------------------------------------------ */

extern void proc_enter_ring3(uint32_t entry, uint32_t esp);

/* Build the user stack: argc at the bottom, then argv pointers, then
 * the argument strings. ESP points at argc. */
static uint32_t build_user_stack(int argc, char **argv)
{
    uint32_t stack_top = USER_AREA_LIMIT - 0x1000;

    /* total = argc slot + argv pointer slots + argv[argc] terminator
     * slot + argument strings (each + NUL). The +1 terminator slot is
     * required: argv_area[argc] = 0 is written after the strings are
     * copied, and without the slot it would clobber argv[0]'s first
     * bytes. */
    int total = 4;
    for (int i = 0; i < argc; i++)
        total += 4 + strlen(argv[i]) + 1;
    total += 4;

    uint32_t sp = (stack_top - total) & ~3u;
    memset((void *)sp, 0, (uint32_t)total);

    uint32_t *argv_area = (uint32_t *)(sp + 4);
    uint32_t str_area = sp + 4 + (argc + 1) * 4;

    for (int i = 0; i < argc; i++) {
        argv_area[i] = str_area;
        int nlen = strlen(argv[i]);
        memcpy((void *)str_area, argv[i], nlen);
        str_area += nlen + 1;
    }
    argv_area[argc] = 0;

    *(uint32_t *)sp = (uint32_t)argc;
    return sp;
}

int proc_run(uint32_t entry, int argc, char **argv)
{
    if (entry == 0)
        return 1;

    proc_exited = 0;
    proc_exit_code = 0;

    uint32_t usp = build_user_stack(argc, argv);
    proc_enter_ring3(entry, usp);

    /* Reached after the program exits via SYS_EXIT */
    return proc_exit_code;
}