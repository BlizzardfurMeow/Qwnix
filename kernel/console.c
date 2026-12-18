#include "console.h"
#include "io.h"
#include "fs.h"
#include "keyboard.h"
#include "string.h"
#include "types.h"
#include <stdarg.h>

/* ---------- VGA text mode 80x25 @ 0xB8000 ---------- */

#define VGA_WIDTH   80
#define VGA_HEIGHT  25
#define VGA_BASE    ((uint16_t *)0x000B8000)
#define VGA_ATTR    0x07            /* white on black */

static int cur_x;
static int cur_y;

/* Redirect target: -1 = screen, >=0 = append to this filesystem node */
static int redirect_node = -1;

/* Pipe buffer for command chaining (cmd1 | cmd2).
 * pipe_write_pos: where the next write goes; pipe_read_pos: where the next read comes from.
 * pipe_len: total bytes written so far. */
#define PIPE_BUF_SIZE 4096
static char pipe_buf[PIPE_BUF_SIZE];
static int pipe_write_pos;
static int pipe_read_pos;
static int pipe_len;

/* Input file for < redirection: -1 = keyboard, >=0 = read from this FS node.
 * input_pos: current read offset in the file. */
static int input_node = -1;
static int input_pos;
static char input_buf[PIPE_BUF_SIZE];  /* slurped file content */
static int input_len;

/* Force EOF on all console input (headless self-test: no keyboard). */
static int input_eof = 0;

/* ---------- COM1 serial (0x3F8) - mirrors all output ---------- */

#define COM1        0x3F8
#define COM1_DATA   (COM1 + 0)
#define COM1_IRQ    (COM1 + 1)   /* also baud divisor low when DLAB=1 */
#define COM1_FCR    (COM1 + 2)
#define COM1_LCR    (COM1 + 3)
#define COM1_MCR    (COM1 + 4)
#define COM1_LSR    (COM1 + 5)

#define LSR_THRE    0x20

/* 1 when a real UART answers at COM1 (probed in serial_init). When no
 * serial device exists (e.g. a GUI boot with no -serial), every register
 * reads 0xFF - including LSR's Data-Ready bit, which would feed endless
 * 0xFF garbage into console input. Serial reads are skipped when absent. */
static int serial_present;

static void serial_init(void)
{
    outb(COM1_IRQ, 0x80);      /* DLAB = 1 */
    outb(COM1_DATA, 0x01);     /* 115200 baud divisor low  */
    outb(COM1_IRQ, 0x00);      /* divisor high */
    outb(COM1_LCR, 0x03);      /* 8N1, DLAB = 0 */
    outb(COM1_FCR, 0xC7);      /* FIFO clear + trigger 14 */
    outb(COM1_MCR, 0x0B);      /* DTR | RTS | OUT2 */
    /* A live 16550 with an empty FIFO reads LSR as THRE (0x20) or a
     * similar partial value; an absent device reads all-ones. */
    serial_present = (inb(COM1_LSR) != 0xFF);
}

static void serial_write(const char *data, int len)
{
    for (int i = 0; i < len; i++) {
        while (!(inb(COM1_LSR) & LSR_THRE))
            io_pause();
        outb(COM1_DATA, (uint8_t)data[i]);
    }
}

/* ---------- VGA helpers ---------- */

static void vga_put_entry_attr(char c, int x, int y, int attr)
{
    VGA_BASE[y * VGA_WIDTH + x] = (uint16_t)((uint8_t)c | (attr << 8));
}

static void vga_put_entry(char c, int x, int y)
{
    vga_put_entry_attr(c, x, y, VGA_ATTR);
}

static void vga_clear_row(int y)
{
    for (int x = 0; x < VGA_WIDTH; x++)
        vga_put_entry(' ', x, y);
}

static void vga_scroll(void)
{
    for (int y = 0; y < VGA_HEIGHT - 1; y++) {
        for (int x = 0; x < VGA_WIDTH; x++)
            VGA_BASE[y * VGA_WIDTH + x] = VGA_BASE[(y + 1) * VGA_WIDTH + x];
    }
    vga_clear_row(VGA_HEIGHT - 1);
    cur_y = VGA_HEIGHT - 1;
    cur_x = 0;
}

static void vga_advance(void)
{
    cur_x++;
    if (cur_x >= VGA_WIDTH) {
        cur_x = 0;
        cur_y++;
        if (cur_y >= VGA_HEIGHT)
            vga_scroll();
    }
}

/* Like vga_advance but never scrolls - used by the direct-VGA writers
 * so the editor can fill the bottom row without shifting the screen. */
static void vga_advance_noscroll(void)
{
    cur_x++;
    if (cur_x >= VGA_WIDTH) {
        cur_x = 0;
        if (cur_y < VGA_HEIGHT - 1)
            cur_y++;
    }
}

static void vga_putc(char c)
{
    switch (c) {
    case '\n':
        cur_x = 0;
        cur_y++;
        if (cur_y >= VGA_HEIGHT)
            vga_scroll();
        break;
    case '\r':
        cur_x = 0;
        break;
    case '\b':
        if (cur_x > 0)
            cur_x--;
        break;
    case '\t':
        do {
            vga_advance();
        } while (cur_x % 8 != 0);
        break;
    default:
        vga_put_entry(c, cur_x, cur_y);
        vga_advance();
        break;
    }
}

/* Point the blinking VGA hardware cursor (CRT controller 0x3D4/0x3D5)
 * at the internal cursor position. */
static void vga_set_hw_cursor(void)
{
    uint16_t pos = (uint16_t)(cur_y * VGA_WIDTH + cur_x);
    outb(0x3D4, 0x0F);
    outb(0x3D5, (uint8_t)(pos & 0xFF));
    outb(0x3D4, 0x0E);
    outb(0x3D5, (uint8_t)(pos >> 8));
}

/* ---------- public API ---------- */

void console_init(void)
{
    serial_init();
    cur_x = cur_y = 0;
    pipe_write_pos = -1;  /* no pipe active initially */
    /* pipe_read_pos MUST also start at -1: it is a static (zeroed by
     * entry.asm), and 0 means "pipe active, reading at offset 0" -
     * console_getchar_raw() would report EOF for every keyboard read,
     * killing the shell input and (with the old prompt loop) causing
     * the infinite "> " scroll. */
    pipe_read_pos = -1;
    console_clear();
}

void console_clear(void)
{
    for (int y = 0; y < VGA_HEIGHT; y++)
        vga_clear_row(y);
    cur_x = cur_y = 0;
    console_sync_cursor();
}

void console_set_target(int node)
{
    redirect_node = node;
}

void console_write(const char *data, int len)
{
    if (redirect_node >= 0) {
        /* Output redirected to a file: do not touch screen or serial */
        fs_append(redirect_node, data, len);
        return;
    }
    if (pipe_write_pos >= 0) {
        /* Output redirected to a pipe: buffer it for the next command */
        for (int i = 0; i < len && pipe_write_pos < PIPE_BUF_SIZE; i++)
            pipe_buf[pipe_write_pos++] = data[i];
        pipe_len = pipe_write_pos;
        return;
    }
    serial_write(data, len);
    for (int i = 0; i < len; i++)
        vga_putc(data[i]);
    /* Keep the blinking hardware cursor glued to the internal cursor so
     * it follows program output and echoed keyboard input. Without this
     * it only moved on console_clear()/console_cursor() and sat stale
     * in the corner while the text advanced underneath it. */
    vga_set_hw_cursor();
}

void console_puts(const char *s)
{
    console_write(s, strlen(s));
}

void console_putc(char c)
{
    console_write(&c, 1);
}

/* Non-blocking COM1 receive: returns the next byte the host sent, or
 * -1 when nothing is pending. Lets the shell be driven from a terminal
 * running QEMU with -serial stdio (no PS/2 keyboard events arrive in
 * that setup, so without this the "keyboard" appears dead). */
static int serial_getchar_nb(void)
{
    if (!serial_present)
        return -1;
    if (inb(COM1_LSR) & 0x01)       /* LSR bit 0: Data Ready */
        return inb(COM1_DATA);
    return -1;
}

/* Read one character from the current input source (keyboard, pipe, or file).
 * Returns the character, or -1 on EOF (pipe/file exhausted). */
static int console_getchar_raw(void)
{
    if (input_eof)
        return -1;   /* headless self-test: never wait for the keyboard */
    if (input_node >= 0) {
        /* Reading from a file: return chars from the slurped buffer */
        if (input_pos >= input_len)
            return -1;  /* EOF */
        return (unsigned char)input_buf[input_pos++];
    }
    if (pipe_read_pos >= 0 && pipe_read_pos < pipe_len) {
        /* Reading from a pipe: return chars from the pipe buffer */
        return (unsigned char)pipe_buf[pipe_read_pos++];
    }
    /* Default: keyboard, plus COM1 serial input so a terminal running
     * QEMU with -serial stdio can type into the shell. Blocks until a
     * character arrives from either source (serial never signals EOF). */
    if (input_node < 0 && pipe_read_pos < 0) {
        for (;;) {
            int c = kbd_getchar_nb();
            if (c >= 0)
                return c;
            int s = serial_getchar_nb();
            if (s >= 0)
                return s;
            io_pause();
        }
    }
    return -1;  /* EOF if pipe is active but exhausted */
}

/* Public wrapper for the syscall stdin (fd 0). */
int console_getchar_raw_pub(void)
{
    return console_getchar_raw();
}

void console_input_eof(void)
{
    input_eof = 1;
}

/* Line editing callback: called by console_gets when a special key is pressed.
 * The callback can modify buf and *len, and should return 1 if it handled the key
 * (console_gets will then redraw the line), or 0 to ignore. */
typedef int (*line_hook_t)(int key, char *buf, int *len);

int console_gets_hooked(char *buf, int maxlen, line_hook_t hook)
{
    int len = 0;
    int line_start_x = cur_x;
    int line_start_y = cur_y;

    for (;;) {
        int c = console_getchar_raw();
        if (c < 0) {
            /* EOF (pipe/file exhausted, or forced EOF): return -1 so the
             * caller can tell "end of input" from an empty line. Without
             * this the shell prompt loop spins forever re-printing the
             * prompt (the headless self-test log used to bloat to >1 MB
             * of "> " spam after the test finished). */
            buf[len] = 0;
            return -1;
        }

        /* Terminals (serial stdio) send CR on Enter; the PS/2 keyboard
         * path delivers LF. Accept both as end-of-line. */
        if (c == '\r')
            c = '\n';

        if (c == '\n') {
            buf[len] = 0;
            console_puts("\n");
            return len;
        }

        if (c == 0x08) {  /* backspace */
            if (len > 0) {
                len--;
                console_puts("\b \b");
            }
            continue;
        }

        /* Special keys (>= 0x100) and Tab: pass to hook if provided */
        if (c >= 0x100 || c == '\t') {
            if (hook && hook(c, buf, &len)) {
                /* Hook handled it: redraw the line from start position */
                cur_x = line_start_x;
                cur_y = line_start_y;
                for (int i = 0; i < len; i++)
                    vga_put_entry(buf[i], cur_x + i, cur_y);
                /* Clear to end of line (simple: just advance cursor) */
                cur_x += len;
                vga_set_hw_cursor();
            }
            continue;
        }

        /* Skip other control codes */
        if (c < 0x20)
            continue;

        if (len < maxlen - 1) {
            buf[len++] = (char)c;
            console_putc((char)c);
        }
    }
}

int console_gets(char *buf, int maxlen)
{
    return console_gets_hooked(buf, maxlen, NULL);
}

/* ---------- direct VGA access (text editor) ---------- */

void console_cursor(int x, int y)
{
    if (x < 0)
        x = 0;
    if (x >= VGA_WIDTH)
        x = VGA_WIDTH - 1;
    if (y < 0)
        y = 0;
    if (y >= VGA_HEIGHT)
        y = VGA_HEIGHT - 1;
    cur_x = x;
    cur_y = y;
    vga_set_hw_cursor();
}

void console_sync_cursor(void)
{
    vga_set_hw_cursor();
}

/* Regression guard: read the hardware cursor back from the CRT
 * controller and report whether it sits at the internal cursor.
 * Returns 0 when in sync, non-zero when it has drifted. */
int console_cursor_synced(void)
{
    outb(0x3D4, 0x0F);
    int lo = inb(0x3D5);
    outb(0x3D4, 0x0E);
    int hi = inb(0x3D5);
    return ((uint16_t)(lo | (hi << 8)) ==
            (uint16_t)(cur_y * VGA_WIDTH + cur_x)) ? 0 : 1;
}

/* ---------- pipe and input redirection ---------- */

void console_pipe_start(void)
{
    pipe_write_pos = 0;
    pipe_read_pos = -1;  /* not reading yet */
    pipe_len = 0;
}

void console_pipe_end(void)
{
    pipe_write_pos = -1;
    pipe_read_pos = -1;
    pipe_len = 0;
}

int console_pipe_get(char *buf, int maxlen)
{
    if (pipe_read_pos < 0) {
        /* Start reading from the pipe */
        pipe_read_pos = 0;
    }
    int n = 0;
    while (n < maxlen - 1 && pipe_read_pos < pipe_len)
        buf[n++] = pipe_buf[pipe_read_pos++];
    buf[n] = 0;
    return n;
}

/* Read all remaining pipe data into buf. Returns the number of bytes read. */
int console_pipe_read_all(char *buf, int maxlen)
{
    if (pipe_read_pos < 0)
        pipe_read_pos = 0;
    int n = 0;
    while (n < maxlen - 1 && pipe_read_pos < pipe_len)
        buf[n++] = pipe_buf[pipe_read_pos++];
    buf[n] = 0;
    return n;
}

void console_input_set(int node)
{
    input_node = node;
    input_pos = 0;
    input_len = 0;
    if (node >= 0) {
        /* Slurp the file into input_buf */
        input_len = fs_read_file(node, input_buf, (int)sizeof(input_buf));
        if (input_len < 0)
            input_len = 0;
    }
}

void console_input_reset(void)
{
    input_node = -1;
    input_pos = 0;
    input_len = 0;
}

void console_vga_write(const char *s, int n, int attr)
{
    for (int i = 0; i < n; i++) {
        vga_put_entry_attr(s[i], cur_x, cur_y, attr);
        vga_advance_noscroll();
    }
}

/* ---------- kprintf ---------- */

#define PRINTF_BUF 1024

static char printf_buf[PRINTF_BUF];
static int printf_pos;

static void pf_putc(char c)
{
    if (printf_pos < PRINTF_BUF - 1)
        printf_buf[printf_pos++] = c;
}

static void pf_pad(char c, int n)
{
    while (n-- > 0)
        pf_putc(c);
}

static void pf_emit_str(const char *s, int width, int left)
{
    if (!s)
        s = "(null)";
    int len = strlen(s);
    int pad = width - len;
    if (pad < 0)
        pad = 0;
    if (!left)
        pf_pad(' ', pad);
    for (int i = 0; i < len; i++)
        pf_putc(s[i]);
    if (left)
        pf_pad(' ', pad);
}

static void pf_emit_num(unsigned long v, int base, int upper,
                        int width, int left, char padchar, char sign)
{
    char digits[32];
    const char *hex = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    int n = 0;

    if (v == 0)
        digits[n++] = '0';
    while (v) {
        digits[n++] = hex[v % base];
        v /= base;
    }

    int total = n + (sign ? 1 : 0);
    int pad = width - total;
    if (pad < 0)
        pad = 0;

    if (!left) {
        if (sign)
            pf_putc(sign);
        pf_pad(padchar, pad);
    }
    for (int i = n - 1; i >= 0; i--)
        pf_putc(digits[i]);
    if (left) {
        if (sign)
            pf_putc(sign);
        pf_pad(padchar, pad);
    }
}

static void pf_vformat(const char *fmt, va_list ap)
{
    const char *f = fmt;

    while (*f && printf_pos < PRINTF_BUF - 1) {
        if (*f != '%') {
            pf_putc(*f++);
            continue;
        }
        f++;

        int left = 0;
        int width = 0;
        char padchar = ' ';

        if (*f == '-') {
            left = 1;
            f++;
        }
        if (*f == '0') {
            padchar = '0';
            f++;
        }
        while (*f >= '0' && *f <= '9') {
            width = width * 10 + (*f - '0');
            f++;
        }

        char conv = *f++;
        if (!conv)
            break;

        switch (conv) {
        case 'd':
        case 'i': {
            long v = va_arg(ap, long);
            char sign = 0;
            unsigned long uv;
            if (v < 0) {
                sign = '-';
                uv = -(unsigned long)v;
            } else {
                uv = (unsigned long)v;
            }
            pf_emit_num(uv, 10, 0, width, left, padchar, sign);
            break;
        }
        case 'u':
            pf_emit_num(va_arg(ap, unsigned long), 10, 0, width, left, padchar, 0);
            break;
        case 'x':
            pf_emit_num(va_arg(ap, unsigned long), 16, 0, width, left, padchar, 0);
            break;
        case 'X':
            pf_emit_num(va_arg(ap, unsigned long), 16, 1, width, left, padchar, 0);
            break;
        case 's':
            pf_emit_str(va_arg(ap, const char *), width, left);
            break;
        case 'c':
            pf_putc((char)va_arg(ap, int));
            break;
        case 'p': {
            unsigned long v = (unsigned long)(uintptr_t)va_arg(ap, void *);
            pf_putc('0');
            pf_putc('x');
            pf_emit_num(v, 16, 0, 8, 0, '0', 0);
            break;
        }
        case '%':
            pf_putc('%');
            break;
        default:
            pf_putc('%');
            pf_putc(conv);
            break;
        }
    }
}

void kprintf(const char *fmt, ...)
{
    va_list ap;

    printf_pos = 0;
    va_start(ap, fmt);
    pf_vformat(fmt, ap);
    va_end(ap);
    printf_buf[printf_pos] = 0;

    console_write(printf_buf, printf_pos);
}