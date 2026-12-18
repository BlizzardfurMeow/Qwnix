#ifndef CONSOLE_H
#define CONSOLE_H

void console_init(void);
void console_clear(void);
void console_putc(char c);
void console_puts(const char *s);
void console_write(const char *data, int len);

/* Redirect all console output to filesystem node `node` (-1 = screen).
 * Used by the shell to implement > and >> redirection. */
void console_set_target(int node);

/* Read a line of input with echo + backspace editing. Returns length,
 * or -1 on end of input (EOF). */
int console_gets(char *buf, int maxlen);

/* Line editing callback for special keys (history, completion).
 * Special keys are >= 0x100; Tab (0x09) is also routed through the hook.
 * Return 1 if the key was handled (buf/len may be modified), 0 to ignore. */
typedef int (*console_line_hook_t)(int key, char *buf, int *len);

/* Read a line with a hook for special keys. Returns length, or -1 on
 * end of input (EOF) - callers must treat -1 as "stop prompting". */
int console_gets_hooked(char *buf, int maxlen, console_line_hook_t hook);

/* --- direct VGA access (used by the text editor; bypasses serial
 *    and redirection) --- */

/* Move the text cursor to (x, y) and make it the blinking hardware
 * cursor position. Also updates the internal cursor. */
void console_cursor(int x, int y);

/* Write n characters at the internal cursor with the given VGA
 * attribute, advancing without scrolling. */
void console_vga_write(const char *s, int n, int attr);

/* Reposition the blinking hardware cursor at the internal cursor. */
void console_sync_cursor(void);

/* Returns 0 when the blinking hardware cursor matches the internal
 * cursor position, non-zero when it has drifted. */
int console_cursor_synced(void);

/* --- self-test support --- */

/* Make console input read as EOF immediately (no keyboard wait). Used
 * by the headless self-test so the shell does not block on input. */
void console_input_eof(void);

/* --- pipe and input redirection (used by the shell) --- */

/* Start a pipe: all console_write output goes to an internal buffer. */
void console_pipe_start(void);

/* End the pipe and reset state. */
void console_pipe_end(void);

/* Read up to maxlen-1 bytes from the pipe into buf (NUL-terminated).
 * Returns the number of bytes read, or 0 if the pipe is exhausted. */
int console_pipe_get(char *buf, int maxlen);

/* Read all remaining pipe data into buf. Returns the number of bytes read. */
int console_pipe_read_all(char *buf, int maxlen);

/* Set the input source: node >= 0 reads from that file, -1 = keyboard. */
void console_input_set(int node);

/* Reset input to keyboard. */
void console_input_reset(void);

/* Read one char from the active input source without line editing.
 * Returns -1 on EOF. Used by the syscall stdin (fd 0). */
int console_getchar_raw_pub(void);

void kprintf(const char *fmt, ...);

#endif /* CONSOLE_H */