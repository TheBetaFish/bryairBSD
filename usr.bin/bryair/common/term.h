/* SPDX-License-Identifier: 0BSD */
/*
 * A terminal in raw mode, for bedit and bpager: keys in, text out. It speaks the
 * escape sequences that the FreeBSD console, xterm and everything since share,
 * and treats all text as UTF-8.
 */
#ifndef BRYAIR_TERM_H
#define BRYAIR_TERM_H

#include <stddef.h>
#include <stdint.h>

#define CTRL_KEY(c)	((c) & 0x1f)

/* term_key returns a character, or one of these, with modifiers added. */
enum {
	KEY_NONE = 0x200000, KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_HOME,
	KEY_END, KEY_PAGE_UP, KEY_PAGE_DOWN, KEY_INSERT, KEY_DELETE, KEY_BACKTAB,
	KEY_PASTE,		/* Pasted text follows, up to KEY_PASTE_END. */
	KEY_PASTE_END,
	KEY_RESIZE,		/* term_rows and term_cols have changed. */
	KEY_INPUT,		/* The other descriptor has something to read. */
	KEY_HANGUP,		/* Time to go: a signal, or the terminal is gone. */
	KEY_WHEEL_UP, KEY_WHEEL_DOWN,	/* Only after term_mouse. */
	KEY_F1 = 0x200100,	/* F2 is KEY_F1 + 1, and so on. */
	KEY_SHIFT = 0x1000000, KEY_ALT = 0x2000000, KEY_CTRL = 0x4000000
};

extern int term_rows, term_cols;

/* alternate: use the second screen, and leave the first as it was. */
void term_open(int alternate);
void term_close(void);
void term_mouse(int on);

/* Waits for a key, at most ms if that isn't -1. other is a descriptor or -1. */
int term_key(int ms, int other);

/*
 * For long work: waits up to ms for other to have something to read, while keys
 * are kept for later. Returns 1 if it has, 0 if not, and -1 after ^C.
 */
int term_wait(int ms, int other);

/* Output is kept until term_flush, so the screen changes in one go. */
void term_put(const char *s, size_t n);
void term_puts(const char *s);
void term_printf(const char *format, ...) __attribute__((format(printf, 1, 2)));
void term_flush(void);

/*
 * The character at s: sets *c and *width, and returns its length in bytes. For a
 * byte that isn't UTF-8, *c is UTF8_BAD, and the length is 1.
 */
#define UTF8_BAD	0xffffffffu
size_t utf8_read(const char *s, size_t n, uint32_t *c, int *width);

/* Writes c into s, which has room for 4 bytes, and returns the length. */
size_t utf8_write(char *s, uint32_t c);

/*
 * Asks for a line of text at the bottom of the screen, starting with what is in
 * buf. Returns 0 if it was cancelled.
 */
int term_ask(const char *question, char *buf, size_t size);

/* The same, but the arrows up and down go through what was typed before. */
struct term_past {
	char *text[32];		/* The newest one is the first. */
	int count;
};
int term_ask_past(const char *question, char *buf, size_t size, struct term_past *past);

#endif
