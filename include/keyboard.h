#ifndef KEYBOARD_H
#define KEYBOARD_H

void kbd_init(void);

/* Blocking read of one character from the PS/2 keyboard.
 * Returns printable chars, '\n', '\b', '\t', control codes (Ctrl+S
 * -> 0x13, ...) or one of the KEY_* special codes below. */
#define KEY_UP     0x100
#define KEY_DOWN   0x101
#define KEY_LEFT   0x102
#define KEY_RIGHT  0x103
#define KEY_HOME   0x104
#define KEY_END    0x105
#define KEY_PGUP   0x106
#define KEY_PGDN   0x107
#define KEY_DEL    0x108

int kbd_getchar(void);

/* Non-blocking: returns -1 when no key byte is pending, otherwise the
 * next decoded character. Used by the console to interleave keyboard
 * and serial (COM1) input. */
int kbd_getchar_nb(void);

int kbd_capslock(void);

#endif /* KEYBOARD_H */