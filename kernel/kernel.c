#include "console.h"
#include "disk.h"
#include "fs.h"
#include "io.h"
#include "keyboard.h"
#include "proc.h"
#include "rtc.h"
#include "shell.h"
#include "ata.h"
#include "string.h"
#include "types.h"
#include "auth.h"

static void banner(void)
{
    kprintf("\n");
    kprintf("================================================\n");
    kprintf("           Qwnix 0.3  (i686)\n");
    kprintf("     a tiny unix-like operating system in C\n");
    kprintf("================================================\n\n");
    kprintf("Type 'help' for a list of commands.\n\n");
}

#ifdef SELFTEST
/* Automated test build: exercise the shell + filesystem headlessly,
 * printing PASS/FAIL to the serial port so it can be checked with
 *   qemu-system-i386 -display none -serial stdio -kernel selftest.bin
 */

static int t_pass, t_fail;

static void expect(int cond, const char *name)
{
    if (cond) {
        t_pass++;
        kprintf("PASS %s\n", name);
    } else {
        t_fail++;
        kprintf("FAIL %s\n", name);
    }
}

static int file_text(int node, char *buf, int max)
{
    int n = fs_read_file(node, buf, max - 1);
    if (n >= 0)
        buf[n] = 0;
    return n;
}

void selftest(void)
{
    char buf[512];
    int node;

    shell_exec("echo hello > /tmp/greet.txt");
    node = fs_resolve("/tmp/greet.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 6 &&
           strcmp(buf, "hello\n") == 0, "echo > file");

    shell_exec("echo world >> /tmp/greet.txt");
    node = fs_resolve("/tmp/greet.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 12 &&
           strcmp(buf, "hello\nworld\n") == 0, "echo >> append");

    shell_exec("mkdir /tmp/dir");
    expect(fs_type(fs_resolve("/tmp/dir", 0)) == FS_TYPE_DIR, "mkdir");

    shell_exec("touch /tmp/new.txt");
    expect(fs_resolve("/tmp/new.txt", 0) > 0, "touch");

    shell_exec("rm /tmp/new.txt");
    expect(fs_resolve("/tmp/new.txt", 0) < 0, "rm");

    shell_exec("cp /tmp/greet.txt /tmp/copy.txt");
    node = fs_resolve("/tmp/copy.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 12 &&
           strcmp(buf, "hello\nworld\n") == 0, "cp");

    shell_exec("mv /tmp/copy.txt /tmp/moved.txt");
    expect(fs_resolve("/tmp/moved.txt", 0) > 0 &&
           fs_resolve("/tmp/copy.txt", 0) < 0, "mv");

    shell_exec("echo \"quoted arg\" > /tmp/q.txt");
    node = fs_resolve("/tmp/q.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 11 &&
           strcmp(buf, "quoted arg\n") == 0, "quoted arguments");

    shell_exec("/scripts/hello.sh");
    expect(fs_resolve("/tmp/scripted.txt", 0) > 0, "program in filesystem");

    shell_exec("cd /tmp");
    expect(shell_get_cwd() == fs_resolve("/tmp", 0), "cd");

    shell_exec("cd ..");
    expect(shell_get_cwd() == FS_ROOT_INO, "cd ..");

    shell_exec("cd /nonexistent");
    expect(shell_get_cwd() == FS_ROOT_INO, "cd to missing dir fails");

    /* --- new text tools (output verified via redirection) --- */

    shell_exec("echo \"a b c\" > /tmp/wc.txt");
    shell_exec("wc /tmp/wc.txt > /tmp/wcout.txt");
    node = fs_resolve("/tmp/wcout.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 18 &&
           strcmp(buf, "1 3 6 /tmp/wc.txt\n") == 0, "wc");

    shell_exec("echo \"hello world\" > /tmp/gr.txt");
    shell_exec("grep hello /tmp/gr.txt > /tmp/grout.txt");
    node = fs_resolve("/tmp/grout.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 12 &&
           strcmp(buf, "hello world\n") == 0, "grep");

    shell_exec("echo l1 > /tmp/h.txt");
    shell_exec("echo l2 >> /tmp/h.txt");
    shell_exec("echo l3 >> /tmp/h.txt");
    shell_exec("head -n 2 /tmp/h.txt > /tmp/hout.txt");
    node = fs_resolve("/tmp/hout.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 6 &&
           strcmp(buf, "l1\nl2\n") == 0, "head -n");

    shell_exec("tail -n 2 /tmp/h.txt > /tmp/tout.txt");
    node = fs_resolve("/tmp/tout.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 6 &&
           strcmp(buf, "l2\nl3\n") == 0, "tail -n");

    /* --- ls: directory listing via redirection. Regression guard:
     * the child walk used to be 1-based, so the FIRST entry of every
     * listing came back as "?" while the rest were fine. --- */

    shell_exec("mkdir /tmp/lsdir");
    shell_exec("ls /tmp > /tmp/lsout.txt");
    node = fs_resolve("/tmp/lsout.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) > 0 &&
           strstr(buf, "lsdir") != NULL && strstr(buf, "moved.txt") != NULL,
           "ls lists entries");

    /* --- ELF32 programs in ring 3: the full path shell -> ELF loader ->
     * iret -> int 0x81 -> SYS_EXIT. hello proves stdout through shell
     * redirection (fd 1 -> console target); probe exercises open/write/
     * read/close/mkdir and argv passing, recording results in a file. --- */

    shell_exec("/bin/hello > /tmp/hello.txt");
    node = fs_resolve("/tmp/hello.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 19 &&
           memcmp(buf, "Hello from ring 3!\n", 19) == 0,
           "ELF program: hello runs in ring 3");

    shell_exec("/bin/probe xyz");
    node = fs_resolve("/tmp/probe.out", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 26 &&
           memcmp(buf, "probe-ok\nargv=xyz\nread-ok\n", 26) == 0,
           "ELF program: syscall round-trip + argv");
    expect(fs_type(fs_resolve("/tmp/probedir", 0)) == FS_TYPE_DIR,
           "ELF program: mkdir syscall");

    /* --- multiuser: /etc/passwd, identity, ownership enforcement.
     * Root may write anywhere; the demo user (uid 1000) only inside
     * their own home (/home/user, owned by them from format). --- */

    expect(fs_resolve("/etc/passwd", 0) > 0, "multiuser: passwd seeded");
    expect(auth_user_count() >= 2, "multiuser: users loaded");

    shell_exec("whoami > /tmp/who.txt");
    node = fs_resolve("/tmp/who.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 5 &&
           strcmp(buf, "root\n") == 0, "multiuser: whoami root");

    shell_exec("su user");
    expect(auth_current_uid() == 1000, "multiuser: su switches uid");
    expect(shell_get_cwd() == fs_resolve("/home/user", 0),
           "multiuser: su cds to home");

    shell_exec("echo nope > /tmp/nope.txt");
    expect(fs_resolve("/tmp/nope.txt", 0) < 0,
           "multiuser: write denied in root-owned dir");

    shell_exec("echo mine > /home/user/mine.txt");
    node = fs_resolve("/home/user/mine.txt", 0);
    expect(node > 0 && fs_uid(node) == 1000,
           "multiuser: file owned by its creator");

    shell_exec("su root");
    expect(auth_current_uid() == 0, "multiuser: su back to root");
    shell_exec("rm /home/user/mine.txt");
    expect(fs_resolve("/home/user/mine.txt", 0) < 0,
           "multiuser: root overrides ownership");
    shell_exec("cd /");

    /* --- blinking cursor regression: the VGA hardware cursor used to
     * only move on console_clear()/console_cursor(), so it stayed
     * stuck in the corner while output and typed input advanced the
     * internal cursor. console_write() now re-syncs it. --- */
    expect(console_cursor_synced() == 0, "hardware cursor follows output");

    /* --- tab completion: complete the last token against builtins,
     * /bin programs and cwd entries. 'ec' -> 'echo' (now a /bin program,
     * unique across all candidate sources); 'cd /tm' -> 'cd /tmp'
     * (cwd dir). --- */
    {
        char comp[64];
        int clen;

        strcpy(comp, "ec");
        clen = 2;
        shell_complete_line(comp, &clen);
        expect(clen == 4 && strcmp(comp, "echo") == 0,
               "tab completion: unique builtin");

        strcpy(comp, "cd tm");
        clen = 5;
        shell_complete_line(comp, &clen);
        expect(clen == 6 && strcmp(comp, "cd tmp") == 0,
               "tab completion: cwd dir");
    }

    int y, mo, d, h, mi, s;
    int rc = rtc_read(&y, &mo, &d, &h, &mi, &s);
    expect(rc == 0 && y >= 2000 && y <= 2099 && mo >= 1 && mo <= 12,
           "date: rtc readable");

    /* --- disk persistence: verify the raw ext2 structures on disk --- */

    static char dbuf[FS_BLOCK_SIZE] __attribute__((aligned(1024)));

    shell_exec("echo disk-persist > /tmp/persist.txt");
    node = fs_resolve("/tmp/persist.txt", 0);
    expect(node > 0, "persist: file created");

    /* ext2 magic at byte 56 of the superblock (FS region block 1) */
    int ok = (disk_read(FS_BASE_LBA + FS_BLOCK_SECTORS, dbuf,
                        FS_BLOCK_SECTORS) == 0);
    expect(ok && (uint8_t)dbuf[56] == 0x53 && (uint8_t)dbuf[57] == 0xEF,
           "persist: ext2 superblock on disk");

    /* directory entry for persist.txt inside /tmp, on disk */
    int tmp = fs_resolve("/tmp", 0);
    int pbn = fs_phys_block(tmp, 0);
    ok = (pbn > 0 &&
          disk_read(FS_BASE_LBA + (uint32_t)pbn * FS_BLOCK_SECTORS,
                    dbuf, FS_BLOCK_SECTORS) == 0);
    int found = 0;
    for (int i = 0; ok && i + 11 <= FS_BLOCK_SIZE; i++)
        if (memcmp(dbuf + i, "persist.txt", 11) == 0)
            found = 1;
    expect(found, "persist: directory entry on disk");

    /* file content, on disk */
    int fb = fs_phys_block(node, 0);
    ok = (fb > 0 &&
          disk_read(FS_BASE_LBA + (uint32_t)fb * FS_BLOCK_SECTORS,
                    dbuf, FS_BLOCK_SECTORS) == 0);
    found = 0;
    for (int i = 0; ok && i + 12 <= FS_BLOCK_SIZE; i++)
        if (memcmp(dbuf + i, "disk-persist", 12) == 0)
            found = 1;
    expect(found, "persist: file data on disk");

    /* ATA fallback backend: write/read round-trip on a scratch block
     * (the image's last block is unused, and the `format` test below
     * erases everything anyway). Skipped when booted without an ATA
     * disk, e.g. via BIOS-only media. */
    if (ata_probe() >= 0) {
        static uint8_t pat[1024] __attribute__((aligned(1024)));
        static uint8_t back[1024] __attribute__((aligned(1024)));
        uint32_t scratch_lba =
            FS_BASE_LBA + (FS_TOTAL_BLOCKS - 1) * FS_BLOCK_SECTORS;
        for (int i = 0; i < 1024; i++)
            pat[i] = (uint8_t)(i * 7 + 3);
        int wok = ata_write(scratch_lba, pat, 2);
        int rok = ata_read(scratch_lba, back, 2);
        int mok = (rok == 0 && memcmp(pat, back, 1024) == 0);
        int aok = (wok == 0 && rok == 0 && mok);
        expect(aok, "ata backend: write/read round-trip");
        memset(pat, 0, sizeof(pat));
        ata_write(scratch_lba, pat, 2);        /* leave the block clean */
    } else {
        kprintf("SKIP ata backend: no ATA disk present\n");
    }

    /* --- format (must be last: it erases everything) --- */

    shell_exec("format -y");
    expect(fs_resolve("/etc/motd", 0) > 0, "format: default tree restored");
    expect(fs_resolve("/tmp/persist.txt", 0) < 0, "format: old files erased");

    kprintf("SELFTEST: %d passed, %d failed\n", t_pass, t_fail);
}
#else
void selftest(void) { }
#endif

void kmain(void)
{
    console_init();
    kbd_init();

    /* Process support: GDT (ring-3 segments), IDT (int 0x81 gate),
     * TSS (kernel stack for ring-3 -> ring-0 transitions), fd table. */
    proc_gdt_init(kernel_stack_top);
    proc_idt_init();

    fs_init();
    proc_fd_init();

    /* Multiuser: load /etc/passwd (root until then). */
    auth_init();

    banner();

#ifdef SELFTEST
    selftest();
    /* Headless run: input is forced to EOF, so the shell loop exits
     * immediately instead of blocking on the keyboard. */
    console_input_eof();
    shell_run();
    for (;;)
        khalt();
#else
    shell_run();
#endif
}