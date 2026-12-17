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

#endif /* SHELL_H */