#include "console.h"
#include "disk.h"
#include "fs.h"
#include "io.h"
#include "keyboard.h"
#include "rtc.h"
#include "shell.h"
#include "ata.h"
#include "string.h"
#include "types.h"

static void banner(void)
{
    kprintf("\n");
    kprintf("================================================\n");
    kprintf("           Qwnix 0.2  (i686)\n");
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

    /* --- blinking cursor regression: the VGA hardware cursor used to
     * only move on console_clear()/console_cursor(), so it stayed
     * stuck in the corner while output and typed input advanced the
     * internal cursor. console_write() now re-syncs it. --- */
    expect(console_cursor_synced() == 0, "hardware cursor follows output");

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
    fs_init();

    banner();

#ifdef SELFTEST
    selftest();
    for (;;)
        khalt();
#else
    shell_run();
#endif
}