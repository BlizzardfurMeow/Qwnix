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
#include "mm.h"
#include "sched.h"
#include "userspace.h"

static void banner(void)
{
    kprintf("\n");
    kprintf("================================================\n");
    kprintf("           Qwnix 0.4  (i686)\n");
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

/* Runs a named seeded program from /bin to completion and returns its
 * exit status. task_spawn + sched_wait is exactly what the shell's
 * foreground dispatch does, so this exercises the real task path. */
static int run_program(const char *name)
{
    int node = fs_resolve("/bin", 0);
    if (node < 0)
        return -1;
    int f = fs_resolve(name, node);
    if (f < 0)
        return -1;

    char *argv[2];
    argv[0] = (char *)name;
    argv[1] = (char *)0;
    proc_set_cwd(fs_resolve("/", 0));
    int pid = task_spawn(name, f, 1, argv);
    if (pid < 0)
        return -1;
    return sched_wait(pid);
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

    /* --- pipes: in-kernel FIFOs replace the old temp-file bridge. The
     * producer fills the pipe, the consumer (cat reading stdin) drains it. */

    shell_exec("echo hello | cat > /tmp/pout.txt");
    node = fs_resolve("/tmp/pout.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 6 &&
           strcmp(buf, "hello\n") == 0, "pipe: 2-stage");

    shell_exec("echo abc | cat | cat > /tmp/pout2.txt");
    node = fs_resolve("/tmp/pout2.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 4 &&
           strcmp(buf, "abc\n") == 0, "pipe: 3-stage chain");

    /* --- text tools batch: sort / uniq / tr / rev, exercised both as
     * file arguments and through pipes (the stdin path). --- */

    shell_exec("echo b > /tmp/s.txt");
    shell_exec("echo a >> /tmp/s.txt");
    shell_exec("echo c >> /tmp/s.txt");
    shell_exec("sort /tmp/s.txt > /tmp/sout.txt");
    node = fs_resolve("/tmp/sout.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 6 &&
           strcmp(buf, "a\nb\nc\n") == 0, "sort: file argument");

    shell_exec("cat /tmp/s.txt | sort > /tmp/sout2.txt");
    node = fs_resolve("/tmp/sout2.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 6 &&
           strcmp(buf, "a\nb\nc\n") == 0, "sort: stdin via pipe");

    shell_exec("echo a > /tmp/u.txt");
    shell_exec("echo a >> /tmp/u.txt");
    shell_exec("echo b >> /tmp/u.txt");
    shell_exec("uniq /tmp/u.txt > /tmp/uout.txt");
    node = fs_resolve("/tmp/uout.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 4 &&
           strcmp(buf, "a\nb\n") == 0, "uniq: adjacent duplicates");

    shell_exec("sort /tmp/u.txt | uniq > /tmp/uout2.txt");
    node = fs_resolve("/tmp/uout2.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 4 &&
           strcmp(buf, "a\nb\n") == 0, "uniq: sort | uniq pipeline");

    shell_exec("echo hello > /tmp/trin.txt");
    shell_exec("tr l L /tmp/trin.txt > /tmp/trout.txt");
    node = fs_resolve("/tmp/trout.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 6 &&
           strcmp(buf, "heLLo\n") == 0, "tr: character translation");

    shell_exec("echo abc > /tmp/r.txt");
    shell_exec("rev /tmp/r.txt > /tmp/rout.txt");
    node = fs_resolve("/tmp/rout.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 4 &&
           strcmp(buf, "cba\n") == 0, "rev: file argument");

    shell_exec("echo abc | rev > /tmp/rout2.txt");
    node = fs_resolve("/tmp/rout2.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 4 &&
           strcmp(buf, "cba\n") == 0, "rev: stdin via pipe");

    /* --- text tools batch 2: seq / cmp / tee / find. --- */

    shell_exec("seq 3 > /tmp/seq1.txt");
    node = fs_resolve("/tmp/seq1.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 6 &&
           strcmp(buf, "1\n2\n3\n") == 0, "seq: 1..LAST");

    shell_exec("seq 1 2 6 > /tmp/seq2.txt");
    node = fs_resolve("/tmp/seq2.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 6 &&
           strcmp(buf, "1\n3\n5\n") == 0, "seq: FIRST INCR LAST");

    shell_exec("echo a > /tmp/c1.txt");
    shell_exec("echo b > /tmp/c2.txt");
    shell_exec("cmp /tmp/c1.txt /tmp/c2.txt > /tmp/cmpout.txt");
    node = fs_resolve("/tmp/cmpout.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 32 &&
           strcmp(buf, "differs: byte 1, line 1, char 1\n") == 0,
           "cmp: first difference");

    /* c1 ("a\n") is a prefix of c3 ("a\nzz\n") -> EOF on the shorter. */
    shell_exec("echo a > /tmp/c3.txt");
    shell_exec("echo zz >> /tmp/c3.txt");
    shell_exec("cmp /tmp/c1.txt /tmp/c3.txt > /tmp/cmpout2.txt");
    node = fs_resolve("/tmp/cmpout2.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 19 &&
           strcmp(buf, "EOF on /tmp/c1.txt\n") == 0, "cmp: EOF on shorter file");

    shell_exec("echo tee-test | tee /tmp/tee.txt > /tmp/teeout.txt");
    node = fs_resolve("/tmp/tee.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 9 &&
           strcmp(buf, "tee-test\n") == 0, "tee: copy to file");
    node = fs_resolve("/tmp/teeout.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 9 &&
           strcmp(buf, "tee-test\n") == 0, "tee: pass-through to stdout");

    shell_exec("mkdir /tmp/fdir");
    shell_exec("mkdir /tmp/fdir/sub");
    shell_exec("touch /tmp/fdir/a.txt");
    shell_exec("find /tmp/fdir > /tmp/fout.txt");
    node = fs_resolve("/tmp/fout.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 40 &&
           strstr(buf, "/tmp/fdir/sub") != NULL &&
           strstr(buf, "/tmp/fdir/a.txt") != NULL,
           "find: recursive listing");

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

    /* --- process model: fork/wait (syscalls 20/21). forktest clones
     * itself: the child inherits memory, changes it privately, writes a
     * marker and exits 7; the parent blocks in wait(), gets the status,
     * verifies its copy was untouched, and checks wait() on a bogus pid
     * fails with ECHILD. --- */

    shell_exec("/bin/forktest");
    node = fs_resolve("/tmp/fk_child.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 8 &&
           strcmp(buf, "child 2\n") == 0,
           "fork: child ran with inherited memory");
    node = fs_resolve("/tmp/fk_status.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 1 &&
           buf[0] == '7',
           "fork: wait returns the child's exit status");
    node = fs_resolve("/tmp/fk_parent.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 9 &&
           strcmp(buf, "parent 1\n") == 0,
           "fork: child's memory changes stay private");
    node = fs_resolve("/tmp/fk_echild.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 10 &&
           strcmp(buf, "echild ok\n") == 0,
           "fork: wait on a bogus pid fails with ECHILD");

    /* --- exec (syscall 22). exectest forks a child that execs itself
     * with argv "child"; the exec'd program sees argc==2, writes a
     * marker file, and exits 0; the parent's wait() gets the status and
     * its own argc is still 1. --- */

    shell_exec("/bin/exectest");
    node = fs_resolve("/tmp/ex_child.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 3 &&
           strcmp(buf, "ok\n") == 0,
           "exec: child ran the new program with new argv");
    node = fs_resolve("/tmp/ex_status.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 1 &&
           buf[0] == '0',
           "exec: wait receives the exec'd program's status");
    node = fs_resolve("/tmp/ex_parent.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 9 &&
           strcmp(buf, "parent 1\n") == 0,
           "exec: parent keeps running after the child execs");

    /* --- environment (builtins set/unset/env + syscall 23). The shell
     * sets QW_TEST; envtest reads it via sys_getenv and prints it
     * through stdout, which "> file" captures. unset removes it; env
     * lists the table; setting the same name again replaces the value. --- */

    shell_exec("set QW_TEST=hello123");
    shell_exec("/bin/envtest > /tmp/env1.txt");
    node = fs_resolve("/tmp/env1.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 15 &&
           strcmp(buf, "value=hello123\n") == 0,
           "env: set + getenv reads the value");
    shell_exec("unset QW_TEST");
    shell_exec("/bin/envtest > /tmp/env2.txt");
    node = fs_resolve("/tmp/env2.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 8 &&
           strcmp(buf, "missing\n") == 0,
           "env: unset removes the variable");
    shell_exec("set QW_TEST=abc");
    shell_exec("env > /tmp/env3.txt");
    node = fs_resolve("/tmp/env3.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 12 &&
           strcmp(buf, "QW_TEST=abc\n") == 0,
           "env: env lists the table");
    shell_exec("set QW_TEST=xyz");
    shell_exec("/bin/envtest > /tmp/env4.txt");
    node = fs_resolve("/tmp/env4.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 10 &&
           strcmp(buf, "value=xyz\n") == 0,
           "env: set replaces an existing value");

    /* --- shell scripting: $0/$1/$# argument expansion, NAME=VALUE
     * assignments (global env), $NAME expansion and $?. The test script
     * is written straight to the filesystem (the selftest runs as root,
     * so the execute-bit check is bypassed). --- */

    {
        static const char scr[] =
            "echo A=$1 B=$# C=$0\n"
            "FOO=bar\n"
            "echo got=$FOO st=$?\n";
        char name[FS_MAX_NAME];
        int parent = fs_resolve_parent("/tmp/m2a.sh", 0, name);
        int sn = fs_create_file(parent, name);
        expect(parent > 0 && sn > 0 &&
               fs_write_file(sn, scr, (int)sizeof(scr) - 1, 0) >= 0,
               "script: test script written");
        shell_exec("/tmp/m2a.sh x y > /tmp/m2a.out");
        node = fs_resolve("/tmp/m2a.out", 0);
        expect(node > 0 && file_text(node, buf, sizeof(buf)) == 35 &&
               strncmp(buf, "A=x B=2 C=/tmp/m2a.sh\n", 22) == 0,
               "script: $0/$1/$# expand the arguments");
        expect(node > 0 && file_text(node, buf, sizeof(buf)) == 35 &&
               strcmp(buf + 22, "got=bar st=0\n") == 0,
               "script: assignment, $NAME and $?");
    }

    /* --- test/[ conditions and $(( )) arithmetic. One script checks
     * both: every echo reports the previous command's status via $?.
     * n=2 then n=$((n+1)) exercises the arithmetic evaluator. --- */

    {
        static const char scr[] =
            "test -f /tmp/m2a.sh\n"
            "echo f=$?\n"
            "test -f /tmp/no_such_file\n"
            "echo g=$?\n"
            "test 2 -lt 3\n"
            "echo h=$?\n"
            "n=2\n"
            "n=$((n+1))\n"
            "echo k=$n\n"
            "[ 1 = 1 ]\n"
            "echo m=$?\n";
        char name[FS_MAX_NAME];
        int parent = fs_resolve_parent("/tmp/m2b.sh", 0, name);
        int sn = fs_create_file(parent, name);
        expect(parent > 0 && sn > 0 &&
               fs_write_file(sn, scr, (int)sizeof(scr) - 1, 0) >= 0,
               "test: condition script written");
        shell_exec("/tmp/m2b.sh > /tmp/m2b.out");
        node = fs_resolve("/tmp/m2b.out", 0);
        expect(node > 0 && file_text(node, buf, sizeof(buf)) == 20 &&
               strcmp(buf, "f=0\ng=1\nh=0\nk=3\nm=0\n") == 0,
               "test: conditions and arithmetic via $?");
    }

    /* --- control flow: if/then/else/fi, while/do/done, for/in/do/done.
     * One script exercises all three: two if statements (true and false
     * branches), a while loop that counts with $(( )) and test, and a
     * for loop over a word list. The whole expected output is 27 bytes:
     *   "A=yes\n" 6   "B=no\n" 5   "C=3\n" 4
     *   "D=x\n" 4  "D=y\n" 4  "D=z\n" 4 --- */

    {
        static const char scr[] =
            "if test -f /tmp/m2a.sh; then\n"
            "  echo A=yes\n"
            "else\n"
            "  echo A=no\n"
            "fi\n"
            "if test -f /tmp/no_such_file; then\n"
            "  echo B=yes\n"
            "else\n"
            "  echo B=no\n"
            "fi\n"
            "n=0\n"
            "while test $n -lt 3; do\n"
            "  n=$((n+1))\n"
            "done\n"
            "echo C=$n\n"
            "for w in x y z; do\n"
            "  echo D=$w\n"
            "done\n";
        char name[FS_MAX_NAME];
        int parent = fs_resolve_parent("/tmp/m2c.sh", 0, name);
        int sn = fs_create_file(parent, name);
        expect(parent > 0 && sn > 0 &&
               fs_write_file(sn, scr, (int)sizeof(scr) - 1, 0) >= 0,
               "flow: control-flow script written");
        shell_exec("/tmp/m2c.sh > /tmp/m2c.out");
        node = fs_resolve("/tmp/m2c.out", 0);
        expect(node > 0 && file_text(node, buf, sizeof(buf)) == 27 &&
               strcmp(buf, "A=yes\nB=no\nC=3\nD=x\nD=y\nD=z\n") == 0,
               "flow: if/while/for run");
    }

    /* --- multiuser + permissions: mode-bit enforcement, password su,
     * chmod/chown. The password files are created as ROOT before the
     * switch to the user (the user cannot write /tmp), and su reads the
     * password from them via '<' redirection. --- */

    expect(fs_resolve("/etc/passwd", 0) > 0, "multiuser: passwd seeded");
    expect(auth_user_count() >= 2, "multiuser: users loaded");

    /* seeded modes: passwd root-only (0600), /bin programs 0755 */
    node = fs_resolve("/etc/passwd", 0);
    expect(fs_mode(node) == 0600, "perm: passwd is 0600");
    node = fs_resolve("/bin/uname", 0);
    expect(fs_mode(node) == 0755, "perm: /bin programs are 0755");

    shell_exec("whoami > /tmp/who.txt");
    node = fs_resolve("/tmp/who.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 5 &&
           strcmp(buf, "root\n") == 0, "multiuser: whoami root");

    /* root prepares password files and a secret file (0600) */
    shell_exec("echo wrong > /tmp/pwbad.txt");
    shell_exec("echo user > /tmp/pw.txt");
    shell_exec("echo root > /tmp/pwr.txt");
    shell_exec("echo topsecret > /tmp/secret.txt");
    shell_exec("chmod 600 /tmp/secret.txt");
    node = fs_resolve("/tmp/secret.txt", 0);
    expect(node > 0 && fs_mode(node) == 0600, "perm: chmod by root");

    /* wrong password is rejected: the uid stays 0 */
    shell_exec("su user < /tmp/pwbad.txt");
    expect(auth_current_uid() == 0,
           "perm: su with wrong password rejected");

    /* correct password: switch + cd to home */
    shell_exec("su user < /tmp/pw.txt");
    expect(auth_current_uid() == 1000, "multiuser: su switches uid");
    expect(shell_get_cwd() == fs_resolve("/home/user", 0),
           "multiuser: su cds to home");

    /* as user: /bin programs run (0755), own home is writable */
    shell_exec("uname > /home/user/u2.txt");
    node = fs_resolve("/home/user/u2.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 15 &&
           strcmp(buf, "Qwnix 0.3 i686\n") == 0,
           "perm: user runs /bin and writes own home");

    /* user cannot write into /tmp (root-owned, 0755) */
    shell_exec("echo nope > /tmp/nope.txt");
    expect(fs_resolve("/tmp/nope.txt", 0) < 0,
           "perm: write denied in root-owned dir");

    /* user can write their own home; files are owned by their creator */
    shell_exec("echo mine > /home/user/mine.txt");
    node = fs_resolve("/home/user/mine.txt", 0);
    expect(node > 0 && fs_uid(node) == 1000,
           "multiuser: file owned by its creator");

    /* the owner may chmod their own files */
    shell_exec("chmod 600 /home/user/mine.txt");
    node = fs_resolve("/home/user/mine.txt", 0);
    expect(node > 0 && fs_mode(node) == 0600, "perm: owner can chmod");

    /* user cannot read root's 0600 secret - cp opens src first, so
     * nothing is created at the destination either */
    shell_exec("cp /tmp/secret.txt /home/user/stolen.txt");
    expect(fs_resolve("/home/user/stolen.txt", 0) < 0,
           "perm: read denied (no leak via cp)");

    /* chown is root-only: the user's attempt changes nothing */
    shell_exec("chown 0:0 /home/user/mine.txt");
    node = fs_resolve("/home/user/mine.txt", 0);
    expect(node > 0 && fs_uid(node) == 1000, "perm: chown is root-only");

    /* exec bit: a script without x cannot run, even for its owner */
    shell_exec("echo \"echo ran > /home/user/ranno.txt\" > /home/user/noexec.sh");
    shell_exec("/home/user/noexec.sh");
    expect(fs_resolve("/home/user/ranno.txt", 0) < 0,
           "perm: exec denied without x bit");
    shell_exec("chmod 755 /home/user/noexec.sh");
    shell_exec("/home/user/noexec.sh");
    node = fs_resolve("/home/user/ranno.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) == 4 &&
           strcmp(buf, "ran\n") == 0, "perm: runs after chmod 755");

    /* back to root (password file created as root, readable by root) */
    shell_exec("su root < /tmp/pwr.txt");
    expect(auth_current_uid() == 0, "multiuser: su back to root");

    /* root can chown anyone's files, and overrides ownership for rm */
    shell_exec("chown 1000:1000 /tmp/secret.txt");
    node = fs_resolve("/tmp/secret.txt", 0);
    expect(node > 0 && fs_uid(node) == 1000, "perm: root can chown");
    shell_exec("rm /home/user/mine.txt");
    expect(fs_resolve("/home/user/mine.txt", 0) < 0,
           "multiuser: root overrides ownership");
    shell_exec("cd /");

    /* --- storage: double-indirect blocks let files grow past the
     * 268 KiB single-indirect cap. 300 KiB > 268 KiB, so blocks past
     * the single-indirect range must allocate via block[13]. --- */
    {
        static char chunk[1024];
        for (int i = 0; i < (int)sizeof(chunk); i++)
            chunk[i] = (char)('A' + (i % 26));
        int big = fs_create_file(fs_resolve("/tmp", 0), "big.txt");
        expect(big > 0, "storage: big file created");
        int ok = 1;
        for (int i = 0; i < 300; i++)
            if (fs_write_file(big, chunk, 1024, 1) < 0) { ok = 0; break; }
        expect(ok && fs_size(big) == 300 * 1024,
               "storage: 300 KiB file (double-indirect)");
        int n = fs_read_at(big, 300 * 1024 - 4, buf, 4);
        expect(n == 4 && memcmp(buf, chunk + 1020, 4) == 0,
               "storage: read back past 268 KiB");
        shell_exec("rm /tmp/big.txt");
        expect(fs_resolve("/tmp/big.txt", 0) < 0,
               "storage: big file removed");
    }

    /* --- tiny C compiler: cc (in /bin) compiles a test program, and the
     * compiled program runs under the ELF loader. The test exercises
     * recursion, arrays, pointer assignment/dereference/address-of,
     * compound assignment, the ternary, break/continue, do-while,
     * char-pointer walks and the syscall builtins, writing
     * "abcde\n172\n42\n" to /tmp/cc_res.txt:
     *   sum fib(0..10)                  143
     *   *q > arr[1]  -> s += 5          148
     *   (s > 100) ? 1 : 0               149
     *   break/continue loop, c = 5      154
     *   *r = 9 via &arr[2]              163
     *   do-while counter d = 4          167
     *   walk msg (5 chars)              172
     *   global gcount = 41, gcount++    42 --- */
    {
        static const char ctsrc[] =
            "int fib(int n) {\n"
            "    if (n < 2) return n;\n"
            "    return fib(n - 1) + fib(n - 2);\n"
            "}\n"
            "\n"
            "int emitnum(int fd, int v) {\n"
            "    if (v > 9) emitnum(fd, v / 10);\n"
            "    char c = '0' + v % 10;\n"
            "    sys_write(fd, &c, 1);\n"
            "    return 0;\n"
            "}\n"
            "\n"
            "int gcount;\n"
            "\n"
            "int main() {\n"
            "    int s;\n"
            "    int i;\n"
            "    int k;\n"
            "    int j;\n"
            "    int c;\n"
            "    int d;\n"
            "    int n;\n"
            "    int m;\n"
            "    int fd;\n"
            "    int arr[4];\n"
            "    int *q;\n"
            "    int *r;\n"
            "    char msg[16];\n"
            "    char *p;\n"
            "\n"
            "    s = 0;\n"
            "    i = 0;\n"
            "    while (i < 11) {\n"
            "        s += fib(i);\n"
            "        i = i + 1;\n"
            "    }\n"
            "\n"
            "    for (k = 0; k < 5; k++)\n"
            "        msg[k] = 'a' + k;\n"
            "    msg[5] = 0;\n"
            "\n"
            "    arr[0] = 7;\n"
            "    arr[1] = 2;\n"
            "    q = arr;\n"
            "    if (*q > arr[1])\n"
            "        s += 5;\n"
            "\n"
            "    m = (s > 100) ? 1 : 0;\n"
            "    s += m;\n"
            "\n"
            "    c = 0;\n"
            "    for (j = 0; j < 8; j++) {\n"
            "        if (j == 2) continue;\n"
            "        if (j == 6) break;\n"
            "        c += 1;\n"
            "    }\n"
            "    s += c;\n"
            "\n"
            "    r = &arr[2];\n"
            "    *r = 9;\n"
            "    s += *r;\n"
            "\n"
            "    d = 0;\n"
            "    do {\n"
            "        d += 1;\n"
            "    } while (d < 4);\n"
            "    s += d;\n"
            "\n"
            "    p = msg;\n"
            "    n = 0;\n"
            "    while (*p != 0) {\n"
            "        n += 1;\n"
            "        p++;\n"
            "    }\n"
            "    s += n;\n"
            "\n"
            "    gcount = 41;\n"
            "    gcount++;\n"
            "\n"
            "    fd = sys_open(\"/tmp/cc_res.txt\", 1 | 0x400);\n"
            "    sys_write(fd, msg, 5);\n"
            "    sys_write(fd, \"\\n\", 1);\n"
            "    emitnum(fd, s);\n"
            "    sys_write(fd, \"\\n\", 1);\n"
            "    emitnum(fd, gcount);\n"
            "    sys_write(fd, \"\\n\", 1);\n"
            "    sys_close(fd);\n"
            "    return 0;\n"
            "}\n";
        shell_exec("rm /tmp/cc_t.c");
        shell_exec("rm /tmp/cc_res.txt");
        int cf = fs_create_file(fs_resolve("/tmp", 0), "cc_t.c");
        expect(cf > 0, "cc: test source created");
        expect(fs_write_file(cf, ctsrc, (int)sizeof(ctsrc) - 1, 0) >= 0 &&
               fs_size(cf) == (int)sizeof(ctsrc) - 1,
               "cc: test source written");
        shell_exec("cc -o /tmp/cc_t /tmp/cc_t.c");
        node = fs_resolve("/tmp/cc_t", 0);
        expect(node > 0 && fs_type(node) == FS_TYPE_FILE,
               "cc: compiles the test program");
        shell_exec("/tmp/cc_t");
        node = fs_resolve("/tmp/cc_res.txt", 0);
        expect(node > 0 && fs_size(node) == 13, "cc: compiled program runs");
        expect(node > 0 && file_text(node, buf, sizeof(buf)) == 13 &&
               strcmp(buf, "abcde\n172\n42\n") == 0,
               "cc: program output correct");
    }

    /* --- cc must reject a syntax error and leave no output file --- */
    {
        static const char badsrc[] = "int main() { int x = ; return 0; }\n";
        shell_exec("rm /tmp/bad.c");
        shell_exec("rm /tmp/bad_t");
        int bf = fs_create_file(fs_resolve("/tmp", 0), "bad.c");
        expect(bf > 0, "cc: bad source created");
        fs_write_file(bf, badsrc, (int)sizeof(badsrc) - 1, 0);
        shell_exec("cc -o /tmp/bad_t /tmp/bad.c");
        expect(fs_resolve("/tmp/bad_t", 0) < 0, "cc: syntax error, no output");
    }

    /* --- cc: structs (value semantics, '.' member access) and libc
     * calls with multiple arguments. The multi-arg path emits a runtime
     * stack-pair swap so cdecl arg1 ends up deepest, which this test
     * validates via sprintf (5 args), strcmp (2), strncmp (3) and
     * strcat (2); strlen is the single-arg regression. The program
     * writes "x=42 c=A n=11\nok\n" (17 bytes) to /tmp/cc_lib.txt:
     *   p.x = 40, then +2                    42
     *   p.c = 'A'                            A
     *   n = strlen("hello")                  5
     *   strcmp("abc","abd") < 0              n = 1
     *   strncmp("hello","hexlo",2) == 0      n += 10 -> 11 --- */
    {
        static const char clisrc[] =
            "struct P {\n"
            "    int x;\n"
            "    char c;\n"
            "};\n"
            "\n"
            "int main() {\n"
            "    struct P p;\n"
            "    char buf[32];\n"
            "    int n;\n"
            "    int fd;\n"
            "\n"
            "    p.x = 40;\n"
            "    p.c = 'A';\n"
            "    p.x = p.x + 2;\n"
            "\n"
            "    n = strlen(\"hello\");\n"
            "    if (strcmp(\"abc\", \"abd\") < 0) n = 1;\n"
            "    if (strncmp(\"hello\", \"hexlo\", 2) == 0) n += 10;\n"
            "\n"
            "    sprintf(buf, \"x=%d c=%c n=%d\\n\", p.x, p.c, n);\n"
            "    strcat(buf, \"ok\\n\");\n"
            "\n"
            "    fd = sys_open(\"/tmp/cc_lib.txt\", 1 | 0x400);\n"
            "    sys_write(fd, buf, strlen(buf));\n"
            "    sys_close(fd);\n"
            "    return 0;\n"
            "}\n";
        shell_exec("rm /tmp/cc_l.c");
        shell_exec("rm /tmp/cc_lt");
        shell_exec("rm /tmp/cc_lib.txt");
        int lf = fs_create_file(fs_resolve("/tmp", 0), "cc_l.c");
        expect(lf > 0, "cc-lib: test source created");
        expect(fs_write_file(lf, clisrc, (int)sizeof(clisrc) - 1, 0) >= 0 &&
               fs_size(lf) == (int)sizeof(clisrc) - 1,
               "cc-lib: test source written");
        shell_exec("cc -o /tmp/cc_lt /tmp/cc_l.c");
        node = fs_resolve("/tmp/cc_lt", 0);
        expect(node > 0 && fs_type(node) == FS_TYPE_FILE,
               "cc-lib: struct + libc program compiles");
        shell_exec("/tmp/cc_lt");
        node = fs_resolve("/tmp/cc_lib.txt", 0);
        expect(node > 0 && fs_size(node) == 17, "cc-lib: compiled program runs");
        expect(node > 0 && file_text(node, buf, sizeof(buf)) == 17 &&
               strcmp(buf, "x=42 c=A n=11\nok\n") == 0,
               "cc-lib: struct fields and libc args correct");
    }

    /* --- cc: unsigned semantics. unsigned comparisons use the unsigned
     * condition codes, >> becomes a logical shift (shr), and char loads
     * zero-extend (movzbl). The program writes "u=2147483647 n=15\n"
     * (18 bytes) to /tmp/cc_u.txt:
     *   u = 5; u = u - 20          0xFFFFFFF1 (wraps around)
     *   u > 0                      unsigned cc: true    -> n = 1
     *   u = -1; u = u >> 1         shr: 0x7FFFFFFF      -> n += 2 -> 3
     *   unsigned char c = 200      movzbl load == 200   -> n += 4 -> 7
     *   unsigned char struct field movzbl load == 250   -> n += 8 -> 15 --- */
    {
        static const char cusrc[] =
            "struct Q {\n"
            "    unsigned char b;\n"
            "};\n"
            "\n"
            "int main() {\n"
            "    unsigned u;\n"
            "    unsigned char c;\n"
            "    struct Q q;\n"
            "    char buf[40];\n"
            "    int n;\n"
            "    int fd;\n"
            "\n"
            "    n = 0;\n"
            "    u = 5;\n"
            "    u = u - 20;\n"
            "    if (u > 0) n += 1;\n"
            "    u = -1;\n"
            "    u = u >> 1;\n"
            "    if (u == 2147483647) n += 2;\n"
            "    c = 200;\n"
            "    if (c == 200) n += 4;\n"
            "    q.b = 250;\n"
            "    if (q.b == 250) n += 8;\n"
            "    sprintf(buf, \"u=%d n=%d\\n\", u, n);\n"
            "    fd = sys_open(\"/tmp/cc_u.txt\", 1 | 0x400);\n"
            "    sys_write(fd, buf, strlen(buf));\n"
            "    sys_close(fd);\n"
            "    return 0;\n"
            "}\n";
        shell_exec("rm /tmp/cc_u.c");
        shell_exec("rm /tmp/cc_ut");
        shell_exec("rm /tmp/cc_u.txt");
        int uf = fs_create_file(fs_resolve("/tmp", 0), "cc_u.c");
        expect(uf > 0, "cc-unsigned: test source created");
        expect(fs_write_file(uf, cusrc, (int)sizeof(cusrc) - 1, 0) >= 0 &&
               fs_size(uf) == (int)sizeof(cusrc) - 1,
               "cc-unsigned: test source written");
        shell_exec("cc -o /tmp/cc_ut /tmp/cc_u.c");
        node = fs_resolve("/tmp/cc_ut", 0);
        expect(node > 0 && fs_type(node) == FS_TYPE_FILE,
               "cc-unsigned: program compiles");
        shell_exec("/tmp/cc_ut");
        node = fs_resolve("/tmp/cc_u.txt", 0);
        expect(node > 0 && fs_size(node) == 18, "cc-unsigned: compiled program runs");
        expect(node > 0 && file_text(node, buf, sizeof(buf)) == 18 &&
               strcmp(buf, "u=2147483647 n=15\n") == 0,
               "cc-unsigned: unsigned semantics correct");
    }

    /* --- multitasking: two background spin programs + wait --- */
    {
        static const char spin1src[] =
            "int main() {\n"
            "    int i;\n"
            "    i = 0;\n"
            "    while (i < 200000) { i = i + 1; }\n"
            "    sys_write(1, \"spin1 done\\n\", 10);\n"
            "    return 0;\n"
            "}\n";
        static const char spin2src[] =
            "int main() {\n"
            "    int i;\n"
            "    i = 0;\n"
            "    while (i < 200000) { i = i + 1; }\n"
            "    sys_write(1, \"spin2 done\\n\", 10);\n"
            "    return 0;\n"
            "}\n";

        shell_exec("rm /tmp/spin1.c");
        shell_exec("rm /tmp/spin2.c");
        shell_exec("rm /tmp/spin1");
        shell_exec("rm /tmp/spin2");

        int s1 = fs_create_file(fs_resolve("/tmp", 0), "spin1.c");
        expect(s1 > 0, "mtask: spin1 source created");
        fs_write_file(s1, spin1src, (int)sizeof(spin1src) - 1, 0);
        int s2 = fs_create_file(fs_resolve("/tmp", 0), "spin2.c");
        expect(s2 > 0, "mtask: spin2 source created");
        fs_write_file(s2, spin2src, (int)sizeof(spin2src) - 1, 0);

        shell_exec("cc -o /tmp/spin1 /tmp/spin1.c");
        node = fs_resolve("/tmp/spin1", 0);
        expect(node > 0 && fs_type(node) == FS_TYPE_FILE,
               "mtask: spin1 compiled");
        shell_exec("cc -o /tmp/spin2 /tmp/spin2.c");
        node = fs_resolve("/tmp/spin2", 0);
        expect(node > 0 && fs_type(node) == FS_TYPE_FILE,
               "mtask: spin2 compiled");

        shell_exec("/tmp/spin1 &");
        shell_exec("/tmp/spin2 &");
        shell_exec("wait");

        expect(sched_ticks() > 0, "mtask: timer ticks advanced");

        /* Verify both programs actually ran: their stdout output went
         * to the console (fd 1), so we can't check the output file.
         * Instead, verify the shell is still responsive and tasks
         * were reaped. */
        shell_exec("echo alive > /tmp/alive.txt");
        node = fs_resolve("/tmp/alive.txt", 0);
        expect(node > 0 && fs_size(node) > 0,
               "mtask: shell responsive after background jobs");

        expect(!sched_any_active(), "mtask: all tasks reaped after wait");
    }

    /* --- segfault: a task that dereferences NULL is killed, the shell survives --- */
    {
        static const char segsrc[] =
            "int main() {\n"
            "    int *p;\n"
            "    p = 0;\n"
            "    *p = 42;\n"
            "    return 0;\n"
            "}\n";

        shell_exec("rm /tmp/seg.c");
        shell_exec("rm /tmp/seg");
        int sg = fs_create_file(fs_resolve("/tmp", 0), "seg.c");
        expect(sg > 0, "segfault: source created");
        fs_write_file(sg, segsrc, (int)sizeof(segsrc) - 1, 0);
        shell_exec("cc -o /tmp/seg /tmp/seg.c");
        node = fs_resolve("/tmp/seg", 0);
        expect(node > 0 && fs_type(node) == FS_TYPE_FILE,
               "segfault: compiled");

        /* Run in foreground: the task faults, the shell survives. */
        shell_exec("/tmp/seg");

        /* Shell must still be alive: run another command. */
        shell_exec("echo ok > /tmp/seg_alive.txt");
        node = fs_resolve("/tmp/seg_alive.txt", 0);
        expect(node > 0 && fs_size(node) > 0,
               "segfault: shell survives, next command works");

        expect(!sched_any_active(), "segfault: no lingering tasks");
    }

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

    /* directory entry for persist.txt inside /tmp, on disk. /tmp holds
     * many entries from the tool tests above, so its directory spans
     * direct and single-indirect blocks - walk the inode straight off
     * the disk (bypassing the block cache the rest of the test runs
     * through) and scan every mapped block for the name. */
    int tmp = fs_resolve("/tmp", 0);
    int found = 0;
    if (tmp > 0) {
        uint32_t itab_blk = FS_BLK_ITAB + ((uint32_t)(tmp - 1) * FS_INODE_SIZE)
                             / FS_BLOCK_SIZE;
        uint32_t itab_off = ((uint32_t)(tmp - 1) * FS_INODE_SIZE)
                            % FS_BLOCK_SIZE;
        if (disk_read(FS_BASE_LBA + itab_blk * FS_BLOCK_SECTORS,
                      dbuf, FS_BLOCK_SECTORS) == 0) {
            fs_inode_raw_t di;
            memcpy(&di, dbuf + itab_off, sizeof(di));
            for (uint32_t blk = 0; blk * FS_BLOCK_SIZE < di.size; blk++) {
                uint32_t pbn;
                if (blk < 12) {
                    pbn = di.block[blk];
                } else {
                    /* single-indirect region: read the indirect block */
                    if (!di.block[12])
                        continue;
                    static uint8_t ibuf[FS_BLOCK_SIZE]
                        __attribute__((aligned(1024)));
                    if (disk_read(FS_BASE_LBA + di.block[12] * FS_BLOCK_SECTORS,
                                  ibuf, FS_BLOCK_SECTORS) != 0)
                        continue;
                    uint32_t idx = blk - 12;
                    memcpy(&pbn, ibuf + idx * 4, 4);
                }
                if (!pbn)
                    continue;
                if (disk_read(FS_BASE_LBA + pbn * FS_BLOCK_SECTORS,
                              dbuf, FS_BLOCK_SECTORS) != 0)
                    continue;
                for (int i = 0; i + 11 <= FS_BLOCK_SIZE; i++)
                    if (memcmp(dbuf + i, "persist.txt", 11) == 0) {
                        found = 1;
                        break;
                    }
            }
        }
    }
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

    /* --- block cache: reads are served from the in-kernel LRU cache,
     * writes stay write-through (the raw checks above prove the disk
     * side). Eviction must reload correctly, and an overwrite must be
     * visible through the cache. --- */
    {
        int ca = fs_create_file(fs_resolve("/tmp", 0), "cache_a.txt");
        expect(ca > 0 && fs_write_file(ca, "cache-alpha-12345", 17, 0) >= 0 &&
               fs_size(ca) == 17,
               "cache: small file written");

        int h0 = fs_cache_hits();
        expect(file_text(ca, buf, sizeof(buf)) == 17 &&
               strcmp(buf, "cache-alpha-12345") == 0 &&
               fs_cache_hits() > h0,
               "cache: read served from cache");

        /* A 40-block file churns the 32-slot cache completely, so
         * cache_a's blocks are evicted and must reload from disk. */
        int cb = fs_create_file(fs_resolve("/tmp", 0), "cache_b.txt");
        expect(cb > 0, "cache: big file created");
        for (int i = 0; i < 40; i++) {
            for (int j = 0; j < FS_BLOCK_SIZE; j++)
                dbuf[j] = (char)('A' + (j & 31));
            fs_write_file(cb, dbuf, FS_BLOCK_SIZE, i ? 1 : 0);
        }
        expect(fs_size(cb) == 40 * FS_BLOCK_SIZE, "cache: big file size");

        int m0 = fs_cache_misses();
        expect(file_text(ca, buf, sizeof(buf)) == 17 &&
               strcmp(buf, "cache-alpha-12345") == 0 &&
               fs_cache_misses() > m0,
               "cache: eviction reloads from disk");

        expect(fs_write_file(ca, "cache-omega-99999", 17, 0) >= 0 &&
               file_text(ca, buf, sizeof(buf)) == 17 &&
               strcmp(buf, "cache-omega-99999") == 0,
               "cache: overwrite visible through cache");
    }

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

    /* --- C library: exercise libc at runtime via a seeded program --- */

    int lrc = run_program("libctest");
    expect(lrc == 0, "libc: libctest exits 0");
    expect(sched_last_exit() == 0, "libc: libctest exit status visible");
    shell_exec("/bin/libctest > /tmp/libcout.txt");
    node = fs_resolve("/tmp/libcout.txt", 0);
    expect(node > 0 && file_text(node, buf, sizeof(buf)) > 0 &&
           strcmp(buf + strlen(buf) - 8, "LIBC OK\n") == 0,
           "libc: printf output ends in LIBC OK");
    expect(node > 0 && file_text(node, buf, sizeof(buf)) > 0 &&
           strstr(buf, "LIBC 7-ok") != (char *)0,
           "libc: printf formatting to stdout");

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

    /* Process support: GDT (ring-3 segments + TSS), IDT (int 0x81 gate,
     * exception vectors, IRQ0 timer), fd table. */
    proc_gdt_init(kernel_stack_top);
    proc_idt_init();

    fs_init();
    proc_fd_init();

    /* Multiuser: load /etc/passwd (root until then). */
    auth_init();

    /* Paging + preemptive multitasking (Qwnix 0.4). */
    mm_init();
    sched_init();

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