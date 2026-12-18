#include "keyboard.h"
#include "io.h"
#include "types.h"

#define DATA_PORT    0x60
#define STATUS_PORT  0x64

#define STATUS_OUT_FULL 0x01

/* PS/2 scancode set 1 -> ASCII maps. Index is the make code. */
static const char kbd_plain[128] = {
    [0x01] = 0x1B,           /* ESC   */
    [0x02] = '1',  [0x03] = '2',  [0x04] = '3',  [0x05] = '4',
    [0x06] = '5',  [0x07] = '6',  [0x08] = '7',  [0x09] = '8',
    [0x0A] = '9',  [0x0B] = '0',  [0x0C] = '-',  [0x0D] = '=',
    [0x0E] = 0x08,           /* Backspace */
    [0x0F] = '\t',
    [0x10] = 'q',  [0x11] = 'w',  [0x12] = 'e',  [0x13] = 'r',
    [0x14] = 't',  [0x15] = 'y',  [0x16] = 'u',  [0x17] = 'i',
    [0x18] = 'o',  [0x19] = 'p',
    [0x1A] = '[',  [0x1B] = ']',
    [0x1C] = '\n',          /* Enter */
    [0x1E] = 'a',  [0x1F] = 's',  [0x20] = 'd',  [0x21] = 'f',
    [0x22] = 'g',  [0x23] = 'h',  [0x24] = 'j',  [0x25] = 'k',
    [0x26] = 'l',
    [0x27] = ';',  [0x28] = '\'', [0x29] = '`',
    [0x2B] = '\\',
    [0x2C] = 'z',  [0x2D] = 'x',  [0x2E] = 'c',  [0x2F] = 'v',
    [0x30] = 'b',  [0x31] = 'n',  [0x32] = 'm',
    [0x33] = ',',  [0x34] = '.',  [0x35] = '/',
    [0x39] = ' ',
};

static const char kbd_shift[128] = {
    [0x02] = '!',  [0x03] = '@',  [0x04] = '#',  [0x05] = '$',
    [0x06] = '%',  [0x07] = '^',  [0x08] = '&',  [0x09] = '*',
    [0x0A] = '(',  [0x0B] = ')',
    [0x0C] = '_',  [0x0D] = '+',
    [0x10] = 'Q',  [0x11] = 'W',  [0x12] = 'E',  [0x13] = 'R',
    [0x14] = 'T',  [0x15] = 'Y',  [0x16] = 'U',  [0x17] = 'I',
    [0x18] = 'O',  [0x19] = 'P',
    [0x1A] = '{',  [0x1B] = '}',
    [0x1E] = 'A',  [0x1F] = 'S',  [0x20] = 'D',  [0x21] = 'F',
    [0x22] = 'G',  [0x23] = 'H',  [0x24] = 'J',  [0x25] = 'K',
    [0x26] = 'L',
    [0x27] = ':',  [0x28] = '"',  [0x29] = '~',
    [0x2B] = '|',
    [0x2C] = 'Z',  [0x2D] = 'X',  [0x2E] = 'C',  [0x2F] = 'V',
    [0x30] = 'B',  [0x31] = 'N',  [0x32] = 'M',
    [0x33] = '<',  [0x34] = '>',  [0x35] = '?',
};

/* Make codes of the navigation/editing keys -> special codes */
static int kbd_special(uint8_t sc)
{
    switch (sc) {
    case 0x47: return KEY_HOME;
    case 0x48: return KEY_UP;
    case 0x49: return KEY_PGUP;
    case 0x4B: return KEY_LEFT;
    case 0x4D: return KEY_RIGHT;
    case 0x4F: return KEY_END;
    case 0x50: return KEY_DOWN;
    case 0x51: return KEY_PGDN;
    case 0x53: return KEY_DEL;
    default:   return 0;
    }
}

static int shift_down = 0;
static int ctrl_down = 0;
static int caps_on = 0;

void kbd_init(void)
{
    /* Flush any pending bytes in the controller output buffer */
    while (inb(STATUS_PORT) & STATUS_OUT_FULL)
        (void)inb(DATA_PORT);
}

int kbd_capslock(void)
{
    return caps_on;
}

/* Non-blocking read of one character from the PS/2 keyboard. Returns -1
 * when no key byte is pending; otherwise the next decoded character
 * (modifier presses, key releases and caps-lock toggles are consumed
 * internally, so at least one real character is returned). */
int kbd_getchar_nb(void)
{
    if (!(inb(STATUS_PORT) & STATUS_OUT_FULL))
        return -1;

    for (;;) {
        uint8_t sc = inb(DATA_PORT);

        /* Modifier press/release (make 0x2A/0x36/0x1D, break 0xAA/0xB6/0x9D) */
        if (sc == 0x2A || sc == 0x36) {
            shift_down = 1;
            continue;
        }
        if (sc == 0xAA || sc == 0xB6) {
            shift_down = 0;
            continue;
        }
        if (sc == 0x1D) {
            ctrl_down = 1;
            continue;
        }
        if (sc == 0x9D) {
            ctrl_down = 0;
            continue;
        }
        /* Caps lock toggle */
        if (sc == 0x3A) {
            caps_on = !caps_on;
            continue;
        }
        /* Key releases have the high bit set - ignore them */
        if (sc & 0x80)
            continue;

        int sp = kbd_special(sc);
        if (sp)
            return sp;

        char c = shift_down ? kbd_shift[sc] : kbd_plain[sc];
        if (!c)
            continue;

        if (caps_on && c >= 'a' && c <= 'z')
            c -= 32;

        /* Ctrl+letter -> control code (Ctrl+S = 0x13, Ctrl+Q = 0x11, ...) */
        if (ctrl_down && c >= 'a' && c <= 'z')
            c &= 0x1F;

        return (int)c;
    }
}

int kbd_getchar(void)
{
    for (;;) {
        int c = kbd_getchar_nb();
        if (c >= 0)
            return c;
        io_pause();
    }
}