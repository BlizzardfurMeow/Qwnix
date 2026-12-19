; Embedded userspace programs.
;
; build.bat (or the Makefile) compiles user/*.c into static ELF32
; executables in build/ BEFORE this file is assembled; the blobs are
; then seeded into /bin by fs_format() via kernel/userspace.c. The
; incbin paths are relative to the project root, which is the nasm
; working directory in both build systems.

section .rodata
global blob_hello_start
global blob_hello_end
global blob_probe_start
global blob_probe_end
global blob_echo_start
global blob_echo_end
global blob_cat_start
global blob_cat_end
global blob_ls_start
global blob_ls_end
global blob_wc_start
global blob_wc_end
global blob_grep_start
global blob_grep_end
global blob_head_start
global blob_head_end
global blob_tail_start
global blob_tail_end
global blob_sort_start
global blob_sort_end
global blob_uniq_start
global blob_uniq_end
global blob_tr_start
global blob_tr_end
global blob_rev_start
global blob_rev_end
global blob_seq_start
global blob_seq_end
global blob_cmp_start
global blob_cmp_end
global blob_tee_start
global blob_tee_end
global blob_find_start
global blob_find_end
global blob_forktest_start
global blob_forktest_end
global blob_exectest_start
global blob_exectest_end
global blob_envtest_start
global blob_envtest_end
global blob_mkdir_start
global blob_mkdir_end
global blob_rmdir_start
global blob_rmdir_end
global blob_touch_start
global blob_touch_end
global blob_rm_start
global blob_rm_end
global blob_cp_start
global blob_cp_end
global blob_mv_start
global blob_mv_end
global blob_uname_start
global blob_uname_end
global blob_date_start
global blob_date_end
global blob_df_start
global blob_df_end
global blob_chmod_start
global blob_chmod_end
global blob_chown_start
global blob_chown_end
global blob_cc_start
global blob_cc_end
global blob_libctest_start
global blob_libctest_end

blob_hello_start:
    incbin "build/hello.elf"
blob_hello_end:

blob_probe_start:
    incbin "build/probe.elf"
blob_probe_end:

blob_echo_start:
    incbin "build/echo.elf"
blob_echo_end:

blob_cat_start:
    incbin "build/cat.elf"
blob_cat_end:

blob_ls_start:
    incbin "build/ls.elf"
blob_ls_end:

blob_wc_start:
    incbin "build/wc.elf"
blob_wc_end:

blob_grep_start:
    incbin "build/grep.elf"
blob_grep_end:

blob_head_start:
    incbin "build/head.elf"
blob_head_end:

blob_tail_start:
    incbin "build/tail.elf"
blob_tail_end:

blob_sort_start:
    incbin "build/sort.elf"
blob_sort_end:

blob_uniq_start:
    incbin "build/uniq.elf"
blob_uniq_end:

blob_tr_start:
    incbin "build/tr.elf"
blob_tr_end:

blob_rev_start:
    incbin "build/rev.elf"
blob_rev_end:

blob_seq_start:
    incbin "build/seq.elf"
blob_seq_end:

blob_cmp_start:
    incbin "build/cmp.elf"
blob_cmp_end:

blob_tee_start:
    incbin "build/tee.elf"
blob_tee_end:

blob_find_start:
    incbin "build/find.elf"
blob_find_end:

blob_forktest_start:
    incbin "build/forktest.elf"
blob_forktest_end:

blob_exectest_start:
    incbin "build/exectest.elf"
blob_exectest_end:

blob_envtest_start:
    incbin "build/envtest.elf"
blob_envtest_end:

blob_mkdir_start:
    incbin "build/mkdir.elf"
blob_mkdir_end:

blob_rmdir_start:
    incbin "build/rmdir.elf"
blob_rmdir_end:

blob_touch_start:
    incbin "build/touch.elf"
blob_touch_end:

blob_rm_start:
    incbin "build/rm.elf"
blob_rm_end:

blob_cp_start:
    incbin "build/cp.elf"
blob_cp_end:

blob_mv_start:
    incbin "build/mv.elf"
blob_mv_end:

blob_uname_start:
    incbin "build/uname.elf"
blob_uname_end:

blob_date_start:
    incbin "build/date.elf"
blob_date_end:

blob_df_start:
    incbin "build/df.elf"
blob_df_end:

blob_chmod_start:
    incbin "build/chmod.elf"
blob_chmod_end:

blob_chown_start:
    incbin "build/chown.elf"
blob_chown_end:

blob_cc_start:
    incbin "build/cc.elf"
blob_cc_end:

blob_libctest_start:
    incbin "build/libctest.elf"
blob_libctest_end: