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

/* Read a line of input with echo + backspace editing. Returns length. */
int console_gets(char *buf, int maxlen);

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

void kprintf(const char *fmt, ...);

#endif /* CONSOLE_H */