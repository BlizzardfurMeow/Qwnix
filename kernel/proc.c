/* Qwnix process support: ELF32 loader + int 0x81 syscall interface.
 *
 * Programs are static ELF32 executables loaded from the filesystem.
 * The kernel builds a GDT with ring-3 segments, an IDT (syscall gate +
 * exception gates + the timer tick), and a TSS; loads the program into
 * its task's physical memory slot (mm.c); the scheduler (sched.c)
 * builds the user stack and enters the program in ring 3.
 *
 * Syscalls (int 0x81): EAX = number, args in EBX..EDI, result in EAX
 * (negative = -errno). See include/proc.h for the ABI. Syscalls run
 * atomically with respect to preemption (in_syscall): the fd table and
 * filesystem state are shared across tasks.
 *
 * Memory layout (QEMU default 128 MiB, kernel identity-mapped at
 * 0x10000, see mm.c):
 *   physical pool at 0x01000000 (16 MiB): per-task 256 KiB slots
 *   virtual 0x00100000: program base (mapped per task)
 *   virtual 0x00C00000: per-task 16 KiB user stack
 */

#include "proc.h"
#include "console.h"
#include "fs.h"
#include "io.h"
#include "mm.h"
#include "rtc.h"
#include "sched.h"
#include "string.h"
#include "types.h"

/* errno values (small, negative returns from syscalls) */
#define EPERM    1
#define ENOENT   2
#define EBADF    9
#define ECHILD   10
#define EAGAIN   11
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

/* The 32-bit TSS (104 bytes). esp0/ss0 are read by the CPU on EVERY
 * ring-3 -> ring-0 transition (syscalls and interrupts from user code),
 * so the scheduler points esp0 at the running task's own kernel stack
 * via proc_set_kernel_stack() before each switch. The old single-task
 * design used one shared interrupt stack; with per-task kernel stacks
 * (sched.c) each transition writes onto the stack the task owns. */
struct tss_desc {
    uint32_t link;        /* 0: unused (no task chaining) */
    uint32_t esp0;        /* 4: kernel stack pointer for this task */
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
} __attribute__((packed));

static struct tss_desc tss_data;

void proc_set_kernel_stack(uint32_t esp0)
{
    tss_data.esp0 = esp0;
}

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
     * Type 0x89 = present, DPL0, 32-bit available TSS. The file-scope
     * tss_data is the single shared TSS; the scheduler points esp0 at the
     * running task's own kernel stack via proc_set_kernel_stack() before
     * each switch (sched.c). */
    memset(&tss_data, 0, sizeof(tss_data));
    tss_data.esp0 = kernel_stack_top;
    tss_data.ss0  = SEL_KERNEL_DS;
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
extern void idt_stub_irq0(void);
extern uint32_t exc_stub_table[32];   /* exception stub addresses (proc_asm.asm) */

int syscall_dispatch(int eax, int ebx, int ecx, int edx,
                     int esi, int edi, uint32_t *gprs);

/* Syscalls run atomically with respect to preemption: the timer tick
 * checks this counter and never switches context mid-dispatch (the
 * fd table and filesystem state are shared across tasks). */
int in_syscall = 0;

extern uint8_t qwnix_idt[];   /* pre-built IDT from proc_asm.asm */

static inline void lidt_load_static(void)
{
    struct { uint16_t limit; uint32_t base; } __attribute__((packed)) p;
    p.limit = 0x7FF;   /* 256 entries * 8 bytes - 1 */
    p.base  = (uint32_t)qwnix_idt;
    __asm__ volatile ("lidt %0" : : "m"(p));
}

/* Install one 32-bit interrupt gate. Layout:
 *   [0:2] offset_low, [2:4] selector, [4] zero, [5] flags, [6:8] offset_high */
static void idt_gate(int vec, uint32_t handler, int dpl)
{
    uint8_t *gate = qwnix_idt + vec * 8;
    gate[0] = (uint8_t)(handler & 0xFF);
    gate[1] = (uint8_t)((handler >> 8) & 0xFF);
    gate[2] = 0x08;                    /* SEL_KERNEL_CS */
    gate[3] = 0x00;
    gate[4] = 0;                       /* zero byte (must be 0) */
    gate[5] = (uint8_t)(0x80 | (dpl << 5) | 0x0E);  /* present | DPL | 32-bit gate */
    gate[6] = (uint8_t)((handler >> 16) & 0xFF);
    gate[7] = 0;
}

void proc_idt_init(void)
{
    /* Patch the static IDT with the real handler addresses (the stubs
     * are above 64 KiB, so nasm cannot emit the split-offset relocation
     * directly), then load IDTR.
     *
     * - vector 0x81: the ring-3 syscall gate (DPL 3 - a software
     *   interrupt from ring 3 must match the gate's DPL). 0x81, not
     *   0x80: Intel reserves 0x80 for the double-fault exception, and
     *   QEMU's TCG decodes int 0x80 as a far call that corrupts the
     *   stack before the gate is dispatched.
     * - vectors 0..31: CPU exceptions (hardware raises them regardless
     *   of the gate's DPL). exc_handler kills a faulting task or halts.
     * - vector 0x20: the PIT timer (IRQ0) - the preemptive tick. */
    idt_gate(SYSCALL_VEC, (uint32_t)idt_stub_0x80, 3);
    for (int v = 0; v < 32; v++)
        idt_gate(v, exc_stub_table[v], 0);
    idt_gate(0x20, (uint32_t)idt_stub_irq0, 0);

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
/* Environment table (shell set/unset/env, syscall SYS_GETENV)         */
/* ------------------------------------------------------------------ */

/* Kernel-global NAME=VALUE table - same sharing model as the fd table
 * and cwd: every task sees the same variables, so fork/exec inheritance
 * is automatic (no per-task copy). The shell's set/unset/env built-ins
 * mutate it; programs read it through sys_getenv. */
static char env_names[ENV_MAX][ENV_NAME_MAX];
static char env_vals[ENV_MAX][ENV_VAL_MAX];
static int  env_n = 0;

/* Find a variable by name; returns the row index or -1. */
static int env_find(const char *name)
{
    for (int i = 0; i < env_n; i++)
        if (strcmp(env_names[i], name) == 0)
            return i;
    return -1;
}

int env_set(const char *name, const char *value)
{
    if (!name || !value)
        return -EINVAL;
    int nl = strlen(name);
    int vl = strlen(value);
    if (nl < 1 || nl >= ENV_NAME_MAX || vl >= ENV_VAL_MAX)
        return -EINVAL;
    int i = env_find(name);
    if (i >= 0) {                       /* replace */
        strcpy(env_vals[i], value);
        return 0;
    }
    if (env_n >= ENV_MAX)
        return -ENFILE;
    strcpy(env_names[env_n], name);
    strcpy(env_vals[env_n], value);
    env_n++;
    return 0;
}

int env_unset(const char *name)
{
    int i = env_find(name);
    if (i < 0)
        return -ENOENT;
    /* swap-remove: keep the table dense */
    if (i < env_n - 1) {
        strcpy(env_names[i], env_names[env_n - 1]);
        strcpy(env_vals[i], env_vals[env_n - 1]);
    }
    env_n--;
    return 0;
}

int env_get(const char *name, char *buf, int len)
{
    if (!name || !buf || len < 1)
        return -EINVAL;
    int i = env_find(name);
    if (i < 0)
        return -ENOENT;
    int vl = strlen(env_vals[i]);
    int c = vl < len - 1 ? vl : len - 1;
    memcpy(buf, env_vals[i], (uint32_t)c);
    buf[c] = 0;
    return vl;
}

int env_count(void)
{
    return env_n;
}

int env_list(char *buf, int len)
{
    int n = 0;
    for (int i = 0; i < env_n; i++) {
        int need = strlen(env_names[i]) + 1 + strlen(env_vals[i]) + 1;
        if (n + need > len)
            break;
        int l = strlen(env_names[i]);
        memcpy(buf + n, env_names[i], (uint32_t)l);
        n += l;
        buf[n++] = '=';
        l = strlen(env_vals[i]);
        memcpy(buf + n, env_vals[i], (uint32_t)l);
        n += l;
        buf[n++] = '\n';
    }
    return n;
}

/* getenv(name, buf, len): copy the value of an environment variable
 * into the caller's buffer (NUL-terminated; truncated to len-1 bytes
 * when it does not fit) and return its full length. -ENOENT when the
 * name is not set. */
static int sys_getenv(const char *name, char *buf, int len)
{
    return env_get(name, buf, len);
}

/* ------------------------------------------------------------------ */
/* Syscall dispatch                                                    */
/* ------------------------------------------------------------------ */

int syscall_dispatch(int eax, int ebx, int ecx, int edx,
                     int esi, int edi, uint32_t *gprs)
{
    (void)esi;
    (void)edi;
    in_syscall++;   /* the tick handler never preempts mid-syscall */
    int rc;
    switch (eax) {
    case SYS_EXIT:    rc = sys_exit(ebx);              break;
    case SYS_READ:    rc = sys_read(ebx, (char *)ecx, edx); break;
    case SYS_WRITE:   rc = sys_write(ebx, (char *)ecx, edx); break;
    case SYS_OPEN:    rc = sys_open((const char *)ebx, ecx); break;
    case SYS_CLOSE:   rc = sys_close(ebx);             break;
    case SYS_MKDIR:   rc = sys_mkdir((const char *)ebx); break;
    case SYS_UNLINK:  rc = sys_unlink((const char *)ebx); break;
    case SYS_RENAME:  rc = sys_rename((const char *)ebx, (const char *)ecx); break;
    case SYS_OPENDIR: rc = sys_opendir((const char *)ebx); break;
    case SYS_READDIR: rc = sys_readdir(ebx, (char *)ecx, edx); break;
    case SYS_STAT:    rc = sys_stat((const char *)ebx, (stat_t *)ecx); break;
    case SYS_DATE:    rc = sys_date((char *)ebx, ecx); break;
    case SYS_RMDIR:   rc = sys_rmdir((const char *)ebx); break;
    case SYS_FSSTAT:  rc = sys_fsstat((int *)ecx);     break;
    case SYS_CHMOD:   rc = sys_chmod((const char *)ebx, ecx); break;
    case SYS_CHOWN:   rc = sys_chown((const char *)ebx, ecx, edx); break;
    case SYS_FORK:    rc = sched_fork(gprs);           break;
    case SYS_WAIT:    rc = sched_wait_user(ebx, gprs); break;
    case SYS_EXEC:    rc = sched_exec_user((const char *)ebx, (char **)ecx); break;
    case SYS_GETENV:  rc = sys_getenv((const char *)ebx, (char *)ecx, edx); break;
    default:          rc = -EINVAL;                    break;
    }
    in_syscall--;
    return rc;
}

/* ------------------------------------------------------------------ */
/* ELF32 loader                                                        */
/* ------------------------------------------------------------------ */

#define PT_LOAD 1

/* ELF loader limits. Headers and segments are read straight from the
 * filesystem into small stack buffers / the task's physical slot, so
 * the kernel needs no whole-file image buffer (that once pushed .bss -
 * and the kernel stack itself - above 0xA0000, into QEMU's ISA hole). */
#define ELF_MAX_PHDRS    16            /* program-header table cap */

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

/* Load the ELF32 program `node` into the physical task slot starting
 * at `dest_phys` and return its entry point, or 0 on failure. Segments
 * are placed at dest_phys + (p_vaddr - USER_VBASE): programs are linked
 * at the fixed base USER_VBASE (user/linker.ld), and the task's page
 * directory maps that virtual range onto the slot, so the program runs
 * unmodified. Writing goes through the kernel's identity map of the
 * pool (mm.c), so dest_phys is directly dereferenceable here. */
uint32_t proc_load_elf(int node, uint32_t dest_phys)
{
    struct elf32_ehdr eh;
    struct elf32_phdr ph[ELF_MAX_PHDRS];

    int got = fs_read_at(node, 0, (char *)&eh, (int)sizeof(eh));
    if (got != (int)sizeof(eh))
        return 0;

    if (eh.e_ident[0] != 0x7F || eh.e_ident[1] != 'E' ||
        eh.e_ident[2] != 'L' || eh.e_ident[3] != 'F')
        return 0;
    if (eh.e_ident[4] != 1)
        return 0;
    if (eh.e_type != 2)
        return 0;
    if (eh.e_machine != 3)
        return 0;
    if (eh.e_phnum == 0 || eh.e_phnum > ELF_MAX_PHDRS ||
        eh.e_phentsize != (uint16_t)sizeof(struct elf32_phdr))
        return 0;

    uint32_t phbytes = (uint32_t)eh.e_phnum * eh.e_phentsize;
    got = fs_read_at(node, eh.e_phoff, (char *)ph, (int)phbytes);
    if (got != (int)phbytes)
        return 0;

    for (int i = 0; i < eh.e_phnum; i++) {
        if (ph[i].p_type != PT_LOAD)
            continue;
        if (ph[i].p_memsz == 0)
            return 0;

        /* Place each segment at its LINK-TIME offset within the slot:
         * the program's own absolute references - the entry point,
         * string/data pointers - were baked in at link time against
         * the fixed base USER_VBASE, and the task's page directory
         * maps that virtual range onto the slot. */
        uint32_t off = ph[i].p_vaddr - USER_VBASE;
        if (ph[i].p_vaddr < USER_VBASE ||
            off + ph[i].p_memsz > SLOT_PAGES * PAGE_SIZE)
            return 0;   /* not linked for the task slot */

        uint32_t dest = dest_phys + off;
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


