/* Qwnix full-screen text editor: `edit FILE`.
 *
 * Line-based editing over the VGA text mode. Arrows/Home/End/PgUp/
 * PgDn move, printable keys insert, Enter splits lines, Backspace and
 * Delete join them. Ctrl+S saves to the disk-backed filesystem,
 * Ctrl+Q or Esc quits. */

#include "shell.h"
#include "console.h"
#include "fs.h"
#include "keyboard.h"
#include "string.h"
#include "types.h"

#define ED_MAX_LINES  200
#define ED_LINE_LEN   78        /* max characters per line */
#define ED_TEXT_ROWS  23        /* text rows 0..22; 23 status, 24 help */
#define ED_COLS       78        /* visible columns per row */

static char ed_lines[ED_MAX_LINES][ED_LINE_LEN + 1];
static int  ed_n;               /* lines in the buffer */
static int  ed_cy, ed_cx;       /* cursor line / column */
static int  ed_top;             /* first visible line */
static int  ed_hscr;            /* first visible column */
static int  ed_mod;             /* unsaved changes? */
static char ed_path[160];
static int  ed_node = -1;       /* file node, -1 = new file */

static char ed_loadbuf[8192];
static char ed_savebuf[8192];

/* ---------- status line ---------- */

static char ed_stat[81];
static char ed_help[81];

static void ed_cat(char **p, const char *s)
{
    while (*s && *p < ed_stat + 79)
        *(*p)++ = *s++;
}

static void ed_cat_num(char **p, int v)
{
    char tmp[12];
    int n = 0;
    if (v == 0)
        tmp[n++] = '0';
    while (v > 0) {
        tmp[n++] = (char)('0' + v % 10);
        v /= 10;
    }
    while (n > 0)
        *(*p)++ = tmp[--n];
}

static void ed_status_build(void)
{
    char *p = ed_stat;
    *p = 0;
    ed_cat(&p, " edit: ");
    ed_cat(&p, ed_path);
    ed_cat(&p, "   line ");
    ed_cat_num(&p, ed_cy + 1);
    ed_cat(&p, ", col ");
    ed_cat_num(&p, ed_cx + 1);
    if (ed_mod)
        ed_cat(&p, "  [MODIFIED]");
    *p = 0;
    int len = (int)strlen(ed_stat);
    while (len < 80)
        ed_stat[len++] = ' ';
    ed_stat[len] = 0;
}

/* ---------- load / save ---------- */

static void ed_split(const char *d, int n)
{
    ed_n = 0;
    int start = 0;

    for (int i = 0; i <= n; i++) {
        if (i == n || d[i] == '\n') {
            if (ed_n >= ED_MAX_LINES) {
                ed_n = -1;          /* too many lines: caller reports it */
                return;
            }
            int len = i - start;
            if (len > ED_LINE_LEN)
                len = ED_LINE_LEN;
            memcpy(ed_lines[ed_n], d + start, len);
            ed_lines[ed_n][len] = 0;
            ed_n++;
            start = i + 1;
        }
    }

    /* A trailing newline should not create an extra empty line */
    if (n > 0 && d[n - 1] == '\n' && ed_n > 0 && ed_lines[ed_n - 1][0] == 0)
        ed_n--;
    if (ed_n == 0) {
        ed_lines[0][0] = 0;
        ed_n = 1;
    }
}

static int ed_load(void)
{
    int node = fs_resolve(ed_path, shell_get_cwd());
    if (node >= 0 && fs_type(node) != FS_TYPE_FILE)
        return -2;                  /* is a directory */

    if (node < 0) {
        ed_node = -1;               /* new file; created on save */
        ed_lines[0][0] = 0;
        ed_n = 1;
        return 0;
    }

    ed_node = node;
    int size = fs_size(node);
    if (size > (int)sizeof(ed_loadbuf) - 1)
        return -1;

    int n = fs_read_file(node, ed_loadbuf, size);
    ed_loadbuf[n] = 0;

    ed_split(ed_loadbuf, n);
    if (ed_n == -1)
        return -1;                  /* too many lines */
    return 0;
}

static int ed_save(void)
{
    int pos = 0;
    for (int i = 0; i < ed_n; i++) {
        int len = (int)strlen(ed_lines[i]);
        if (pos + len + 1 > (int)sizeof(ed_savebuf))
            return -1;
        memcpy(ed_savebuf + pos, ed_lines[i], len);
        pos += len;
        ed_savebuf[pos++] = '\n';
    }

    if (ed_node < 0) {
        char name[FS_MAX_NAME];
        int parent = fs_resolve_parent(ed_path, shell_get_cwd(), name);
        if (parent < 0 || !name[0])
            return -1;
        ed_node = fs_create_file(parent, name);
        if (ed_node < 0)
            return -1;
    }

    if (fs_write_file(ed_node, ed_savebuf, pos, 0) < 0)
        return -1;

    ed_mod = 0;
    return 0;
}

/* ---------- editing operations ---------- */

static void ed_clamp_cx(void)
{
    int len = (int)strlen(ed_lines[ed_cy]);
    if (ed_cx > len)
        ed_cx = len;
    if (ed_cx < 0)
        ed_cx = 0;
}

static void ed_insert_str(const char *s, int n)
{
    char *line = ed_lines[ed_cy];
    int len = (int)strlen(line);

    if (len + n > ED_LINE_LEN)
        n = ED_LINE_LEN - len;
    if (n <= 0)
        return;

    if (ed_cx < len)
        memmove(line + ed_cx + n, line + ed_cx, len - ed_cx);
    memcpy(line + ed_cx, s, n);
    ed_cx += n;
    ed_mod = 1;
}

static void ed_enter(void)
{
    if (ed_n >= ED_MAX_LINES)
        return;

    char *line = ed_lines[ed_cy];
    int len = (int)strlen(line);
    char rest[ED_LINE_LEN + 1];

    int restlen = len - ed_cx;
    if (restlen < 0)
        restlen = 0;
    memcpy(rest, line + ed_cx, restlen);
    rest[restlen] = 0;
    line[ed_cx] = 0;

    for (int i = ed_n; i > ed_cy + 1; i--)
        memcpy(ed_lines[i], ed_lines[i - 1], ED_LINE_LEN + 1);
    strcpy(ed_lines[ed_cy + 1], rest);

    ed_n++;
    ed_cy++;
    ed_cx = 0;
    ed_mod = 1;
}

static void ed_backspace(void)
{
    char *line = ed_lines[ed_cy];
    int len = (int)strlen(line);

    if (ed_cx > 0) {
        memmove(line + ed_cx - 1, line + ed_cx, len - ed_cx + 1);
        ed_cx--;
        ed_mod = 1;
    } else if (ed_cy > 0) {
        /* join with the end of the previous line */
        char *prev = ed_lines[ed_cy - 1];
        int plen = (int)strlen(prev);
        int room = ED_LINE_LEN - plen;
        int take = len < room ? len : room;
        memcpy(prev + plen, line, take);
        prev[plen + take] = 0;
        memmove(line, line + take, len - take + 1);
        ed_cy--;
        ed_cx = plen + take;
        ed_mod = 1;
    }
}

static void ed_delete(void)
{
    char *line = ed_lines[ed_cy];
    int len = (int)strlen(line);

    if (ed_cx < len) {
        memmove(line + ed_cx, line + ed_cx + 1, len - ed_cx);
        ed_mod = 1;
    } else if (ed_cy + 1 < ed_n) {
        /* pull the start of the next line onto this one */
        char *next = ed_lines[ed_cy + 1];
        int nlen = (int)strlen(next);
        int room = ED_LINE_LEN - len;
        int take = nlen < room ? nlen : room;
        memcpy(line + len, next, take);
        line[len + take] = 0;
        memmove(next, next + take, nlen - take + 1);
        ed_mod = 1;
    }
}

/* ---------- drawing ---------- */

static void ed_draw(void)
{
    if (ed_cx < ed_hscr)
        ed_hscr = ed_cx;
    if (ed_cx >= ed_hscr + ED_COLS)
        ed_hscr = ed_cx - ED_COLS + 1;
    if (ed_cy < ed_top)
        ed_top = ed_cy;
    if (ed_cy >= ed_top + ED_TEXT_ROWS)
        ed_top = ed_cy - ED_TEXT_ROWS + 1;

    console_clear();

    for (int row = 0; row < ED_TEXT_ROWS; row++) {
        int li = ed_top + row;
        console_cursor(0, row);
        if (li < ed_n) {
            const char *line = ed_lines[li];
            int len = (int)strlen(line);
            if (len > ed_hscr) {
                int n = len - ed_hscr;
                if (n > ED_COLS)
                    n = ED_COLS;
                console_vga_write(line + ed_hscr, n, 0x07);
            }
        }
    }

    ed_status_build();
    console_cursor(0, 23);
    console_vga_write(ed_stat, 80, 0x70);

    console_cursor(0, 24);
    console_vga_write(ed_help, 80, 0x08);

    console_cursor(ed_cx - ed_hscr, ed_cy - ed_top);
}

/* ---------- entry point ---------- */

int cmd_edit(int argc, char **argv)
{
    if (argc != 2) {
        kprintf("usage: edit FILE\n");
        return 1;
    }

    strncpy(ed_path, argv[1], sizeof(ed_path) - 1);
    ed_path[sizeof(ed_path) - 1] = 0;

    int rc = ed_load();
    if (rc == -2) {
        kprintf("edit: %s: is a directory\n", ed_path);
        return 1;
    }
    if (rc < 0) {
        kprintf("edit: %s: file too large\n", ed_path);
        return 1;
    }

    ed_cy = ed_cx = ed_top = ed_hscr = 0;
    ed_mod = 0;

    strcpy(ed_help,
           "-- arrows: move | Enter: new line | Ctrl-S: save "
           "| Ctrl-Q or Esc: quit --");
    {
        int len = (int)strlen(ed_help);
        while (len < 80)
            ed_help[len++] = ' ';
        ed_help[len] = 0;
    }

    for (;;) {
        ed_draw();
        int c = kbd_getchar();

        if (c == '\n') {
            ed_enter();
        } else if (c == 0x08) {
            ed_backspace();
        } else if (c == '\t') {
            ed_insert_str("    ", 4);
        } else if (c == 0x11 || c == 0x1B) {   /* Ctrl+Q / Esc: quit */
            break;
        } else if (c == 0x13) {                /* Ctrl+S: save */
            if (ed_save() < 0) {
                /* show a transient message on the status line */
                console_cursor(0, 23);
                console_vga_write(" SAVE FAILED - file system full?       ",
                                  47, 0x74);
                for (int i = 0; i < 4000000; i++)
                    ;
            }
        } else if (c == KEY_UP) {
            if (ed_cy > 0) {
                ed_cy--;
                ed_clamp_cx();
            }
        } else if (c == KEY_DOWN) {
            if (ed_cy + 1 < ed_n) {
                ed_cy++;
                ed_clamp_cx();
            }
        } else if (c == KEY_LEFT) {
            if (ed_cx > 0)
                ed_cx--;
            else if (ed_cy > 0) {
                ed_cy--;
                ed_cx = (int)strlen(ed_lines[ed_cy]);
            }
        } else if (c == KEY_RIGHT) {
            if (ed_cx < (int)strlen(ed_lines[ed_cy]))
                ed_cx++;
            else if (ed_cy + 1 < ed_n) {
                ed_cy++;
                ed_cx = 0;
            }
        } else if (c == KEY_HOME) {
            ed_cx = 0;
        } else if (c == KEY_END) {
            ed_cx = (int)strlen(ed_lines[ed_cy]);
        } else if (c == KEY_PGUP) {
            ed_cy -= ED_TEXT_ROWS;
            if (ed_cy < 0)
                ed_cy = 0;
            ed_clamp_cx();
        } else if (c == KEY_PGDN) {
            ed_cy += ED_TEXT_ROWS;
            if (ed_cy >= ed_n)
                ed_cy = ed_n - 1;
            ed_clamp_cx();
        } else if (c == KEY_DEL) {
            ed_delete();
        } else if (c >= 32 && c <= 126) {
            char ch = (char)c;
            ed_insert_str(&ch, 1);
        }
    }

    console_clear();
    console_sync_cursor();
    return 0;
}