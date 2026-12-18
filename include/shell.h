#ifndef SHELL_H
#define SHELL_H

typedef struct {
    const char *name;
    int (*fn)(int argc, char **argv);
    const char *help;
} cmd_t;

/* Built-in commands, defined in tools.c */
extern const cmd_t builtin_cmds[];
extern const int builtin_cmds_count;

void shell_run(void);
void shell_exec(const char *line);
int  shell_get_cwd(void);
void shell_set_cwd(int node);
void shell_print_pwd(void);

/* Tab completion hook: completes the last token of `buf` in place
 * (updating *len) against builtins and cwd entries. Exposed for the
 * headless self-test. Returns 1 when handled. */
int shell_complete_line(char *buf, int *len);

#endif /* SHELL_H */