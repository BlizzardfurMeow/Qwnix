#include "userspace.h"
#include "fs.h"

/* ELF images embedded by kernel/userblobs.asm. */
extern uint8_t blob_hello_start[], blob_hello_end[];
extern uint8_t blob_probe_start[], blob_probe_end[];
extern uint8_t blob_echo_start[],  blob_echo_end[];
extern uint8_t blob_cat_start[],   blob_cat_end[];
extern uint8_t blob_ls_start[],    blob_ls_end[];
extern uint8_t blob_wc_start[],    blob_wc_end[];
extern uint8_t blob_grep_start[],  blob_grep_end[];
extern uint8_t blob_head_start[],  blob_head_end[];
extern uint8_t blob_tail_start[],  blob_tail_end[];
extern uint8_t blob_sort_start[],  blob_sort_end[];
extern uint8_t blob_uniq_start[],  blob_uniq_end[];
extern uint8_t blob_tr_start[],    blob_tr_end[];
extern uint8_t blob_rev_start[],   blob_rev_end[];
extern uint8_t blob_seq_start[],   blob_seq_end[];
extern uint8_t blob_cmp_start[],   blob_cmp_end[];
extern uint8_t blob_tee_start[],   blob_tee_end[];
extern uint8_t blob_find_start[],  blob_find_end[];
extern uint8_t blob_forktest_start[], blob_forktest_end[];
extern uint8_t blob_exectest_start[], blob_exectest_end[];
extern uint8_t blob_envtest_start[], blob_envtest_end[];
extern uint8_t blob_mkdir_start[], blob_mkdir_end[];
extern uint8_t blob_rmdir_start[], blob_rmdir_end[];
extern uint8_t blob_touch_start[], blob_touch_end[];
extern uint8_t blob_rm_start[],    blob_rm_end[];
extern uint8_t blob_cp_start[],    blob_cp_end[];
extern uint8_t blob_mv_start[],    blob_mv_end[];
extern uint8_t blob_uname_start[], blob_uname_end[];
extern uint8_t blob_date_start[],  blob_date_end[];
extern uint8_t blob_df_start[],    blob_df_end[];
extern uint8_t blob_chmod_start[], blob_chmod_end[];
extern uint8_t blob_chown_start[], blob_chown_end[];
extern uint8_t blob_cc_start[],    blob_cc_end[];
extern uint8_t blob_libctest_start[], blob_libctest_end[];

static struct user_blob blobs[] = {
    { "hello", blob_hello_start, blob_hello_end },
    { "probe", blob_probe_start, blob_probe_end },
    { "echo",  blob_echo_start,  blob_echo_end },
    { "cat",   blob_cat_start,   blob_cat_end },
    { "ls",    blob_ls_start,    blob_ls_end },
    { "wc",    blob_wc_start,    blob_wc_end },
    { "grep",  blob_grep_start,  blob_grep_end },
    { "head",  blob_head_start,  blob_head_end },
    { "tail",  blob_tail_start,  blob_tail_end },
    { "sort",  blob_sort_start,  blob_sort_end },
    { "uniq",  blob_uniq_start,  blob_uniq_end },
    { "tr",    blob_tr_start,    blob_tr_end },
    { "rev",   blob_rev_start,   blob_rev_end },
    { "seq",   blob_seq_start,   blob_seq_end },
    { "cmp",   blob_cmp_start,   blob_cmp_end },
    { "tee",   blob_tee_start,   blob_tee_end },
    { "find",  blob_find_start,  blob_find_end },
    { "forktest", blob_forktest_start, blob_forktest_end },
    { "exectest", blob_exectest_start, blob_exectest_end },
    { "envtest", blob_envtest_start, blob_envtest_end },
    { "mkdir", blob_mkdir_start, blob_mkdir_end },
    { "rmdir", blob_rmdir_start, blob_rmdir_end },
    { "touch", blob_touch_start, blob_touch_end },
    { "rm",    blob_rm_start,    blob_rm_end },
    { "cp",    blob_cp_start,    blob_cp_end },
    { "mv",    blob_mv_start,    blob_mv_end },
    { "uname", blob_uname_start, blob_uname_end },
    { "date",  blob_date_start,  blob_date_end },
    { "df",    blob_df_start,    blob_df_end },
    { "chmod", blob_chmod_start, blob_chmod_end },
    { "chown", blob_chown_start, blob_chown_end },
    { "cc",    blob_cc_start,    blob_cc_end },
    { "libctest", blob_libctest_start, blob_libctest_end },
};

#define N_BLOBS ((int)(sizeof(blobs) / sizeof(blobs[0])))

int user_blob_count(void)
{
    return N_BLOBS;
}

const struct user_blob *user_blob_get(int i)
{
    return (i >= 0 && i < N_BLOBS) ? &blobs[i] : (const struct user_blob *)0;
}

uint32_t user_blob_size(int i)
{
    const struct user_blob *b = user_blob_get(i);
    return b ? (uint32_t)(b->end - b->start) : 0;
}

void user_seed_bin(int dir)
{
    for (int i = 0; i < N_BLOBS; i++) {
        int f = fs_create_file(dir, blobs[i].name);
        if (f > 0) {
            fs_write_file(f, (const char *)blobs[i].start,
                          (int)user_blob_size(i), 0);
            /* /bin programs are executable by everyone (0755) */
            fs_set_mode(f, 0755);
        }
    }
}