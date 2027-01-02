/* SPDX-License-Identifier: 0BSD */
#include "term.h"

#include <sys/ioctl.h>

#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <locale.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>
#include <wchar.h>

int term_rows = 24, term_cols = 80;

static int tty = -1, is_open, on_alternate, mouse;
static struct termios before;
static volatile sig_atomic_t resized, dying;

static char *out;
static size_t out_len, out_cap;

static unsigned char in[256];	/* Bytes read but not used yet. */
static size_t in_len;

static void
on_signal(int sig)
{
	if (sig == SIGWINCH)
		resized = 1;
	else
		dying = 1;
}

static void
get_size(void)
{
	struct winsize size;

	if (!ioctl(tty, TIOCGWINSZ, &size) && size.ws_row && size.ws_col) {
		term_rows = size.ws_row;
		term_cols = size.ws_col;
	}
}

void
term_open(int alternate)
{
	static int once;
	struct termios raw;

	if (is_open)
		return;
	if (!once) {
		struct sigaction act;

		once = 1;
		/* Only for wcwidth(3); the text is UTF-8 whatever this says. */
		if (!setlocale(LC_CTYPE, "") || MB_CUR_MAX == 1)
			(void)setlocale(LC_CTYPE, "C.UTF-8");
		if ((tty = open("/dev/tty", O_RDWR | O_CLOEXEC)) < 0) {
			if (!isatty(STDIN_FILENO))
				err(1, "/dev/tty");
			tty = STDIN_FILENO;
		}
		memset(&act, 0, sizeof(act));
		act.sa_handler = on_signal;	/* No SA_RESTART, to wake poll. */
		sigaction(SIGWINCH, &act, NULL);
		sigaction(SIGTERM, &act, NULL);
		sigaction(SIGHUP, &act, NULL);
		act.sa_handler = SIG_IGN;
		sigaction(SIGPIPE, &act, NULL);
		atexit(term_close);
	}
	if (tcgetattr(tty, &before))
		err(1, "the terminal");
	raw = before;
	raw.c_iflag &= ~(tcflag_t)(BRKINT | ICRNL | INLCR | IGNCR | INPCK |
	    ISTRIP | IXON | IXOFF);
	raw.c_oflag &= ~(tcflag_t)OPOST;
	raw.c_cflag |= CS8;
	raw.c_lflag &= ~(tcflag_t)(ECHO | ICANON | IEXTEN | ISIG);
	raw.c_cc[VMIN] = 1;
	raw.c_cc[VTIME] = 0;
	if (tcsetattr(tty, TCSAFLUSH, &raw))
		err(1, "the terminal");
	is_open = 1;
	on_alternate = alternate;
	get_size();
	/* Second screen, bracketed paste. */
	term_puts(alternate ? "\033[?1049h\033[?2004h" : "\033[?2004h");
	if (mouse)
		term_mouse(1);
	term_flush();
}

/* The wheel: clicks come as well, and are left out. */
void
term_mouse(int on)
{
	mouse = on;
	if (is_open)
		term_puts(on ? "\033[?1000h\033[?1006h" : "\033[?1006l\033[?1000l");
}

void
term_close(void)
{
	if (!is_open)
		return;
	if (mouse)
		term_puts("\033[?1006l\033[?1000l");
	term_puts("\033[m\033[?25h\033[?2004l");
	if (on_alternate)
		term_puts("\033[?1049l");
	term_flush();
	tcsetattr(tty, TCSAFLUSH, &before);
	is_open = 0;
}

void
term_put(const char *s, size_t n)
{
	if (out_len + n > out_cap) {
		size_t cap = (out_len + n) * 2;
		char *p = realloc(out, cap);

		if (!p) {
			is_open = 0;	/* So that closing doesn't get here again. */
			tcsetattr(tty, TCSAFLUSH, &before);
			err(1, NULL);
		}
		out = p;
		out_cap = cap;
	}
	if (n)
		memcpy(out + out_len, s, n);
	out_len += n;
}

void
term_puts(const char *s)
{
	term_put(s, strlen(s));
}

void
term_printf(const char *format, ...)
{
	char buf[1024];
	va_list ap;
	int n;

	va_start(ap, format);
	n = vsnprintf(buf, sizeof(buf), format, ap);
	va_end(ap);
	if (n > 0)
		term_put(buf, (size_t)n < sizeof(buf) ? (size_t)n :
		    sizeof(buf) - 1);
}

void
term_flush(void)
{
	size_t done = 0;

	while (done < out_len) {
		ssize_t n = write(tty, out + done, out_len - done);

		if (n > 0)
			done += (size_t)n;
		else if (n < 0 && errno == EAGAIN)
			(void)poll(&(struct pollfd){ .fd = tty,
			    .events = POLLOUT }, 1, 1000);
		else if (!(n < 0 && errno == EINTR && !dying))
			break;
	}
	out_len = 0;
}

/* UTF-8. */

size_t
utf8_read(const char *text, size_t n, uint32_t *c, int *width)
{
	const unsigned char *s = (const unsigned char *)text;
	size_t len;
	uint32_t v, least;

	*width = 1;
	if (!n) {
		*c = 0;
		return 0;
	}
	if (s[0] < 0x80) {
		*c = s[0];
		return 1;
	}
	if (s[0] >= 0xc2 && s[0] < 0xe0) {
		len = 2;
		v = s[0] & 0x1f;
		least = 0x80;
	} else if (s[0] >= 0xe0 && s[0] < 0xf0) {
		len = 3;
		v = s[0] & 0x0f;
		least = 0x800;
	} else if (s[0] >= 0xf0 && s[0] < 0xf5) {
		len = 4;
		v = s[0] & 0x07;
		least = 0x10000;
	} else
		goto bad;
	if (len > n)
		goto bad;
	for (size_t i = 1; i < len; i++) {
		if ((s[i] & 0xc0) != 0x80)
			goto bad;
		v = v << 6 | (s[i] & 0x3f);
	}
	if (v < least || v > 0x10ffff || (v >= 0xd800 && v < 0xe000))
		goto bad;
	*c = v;
	*width = wcwidth((wchar_t)v);
	if (*width < 0) {
		/* Control characters from 0x80 on aren't fit to show. */
		if (v < 0xa0)
			goto bad;
		*width = 1;
	}
	return len;
bad:
	*c = UTF8_BAD;
	return 1;
}

size_t
utf8_write(char *s, uint32_t c)
{
	if (c < 0x80) {
		s[0] = (char)c;
		return 1;
	}
	if (c < 0x800) {
		s[0] = (char)(0xc0 | c >> 6);
		s[1] = (char)(0x80 | (c & 0x3f));
		return 2;
	}
	if (c < 0x10000) {
		s[0] = (char)(0xe0 | c >> 12);
		s[1] = (char)(0x80 | (c >> 6 & 0x3f));
		s[2] = (char)(0x80 | (c & 0x3f));
		return 3;
	}
	s[0] = (char)(0xf0 | c >> 18);
	s[1] = (char)(0x80 | (c >> 12 & 0x3f));
	s[2] = (char)(0x80 | (c >> 6 & 0x3f));
	s[3] = (char)(0x80 | (c & 0x3f));
	return 4;
}

/* Keys. */

/* Makes sure there are at least want bytes, waiting ms for each next lot. */
static int
fill(size_t want, int ms)
{
	while (in_len < want) {
		struct pollfd p = { .fd = tty, .events = POLLIN };
		ssize_t n;

		if (poll(&p, 1, ms) <= 0)
			return 0;
		n = read(tty, in + in_len, sizeof(in) - in_len);
		if (n == 0 || (n < 0 && errno != EINTR && errno != EAGAIN)) {
			dying = 1;
			return 0;
		}
		if (n > 0)
			in_len += (size_t)n;
	}
	return 1;
}

static void
use(size_t n)
{
	memmove(in, in + n, in_len - n);
	in_len -= n;
}

int
term_wait(int ms, int other)
{
	struct pollfd p[2] = { { .fd = tty, .events = POLLIN },
	    { .fd = other, .events = POLLIN } };

	if (in_len < sizeof(in) && poll(p, 2, ms) > 0 && p[0].revents)
		(void)fill(in_len + 1, 0);
	if (dying)
		return -1;
	if (memchr(in, CTRL_KEY('c'), in_len)) {
		in_len = 0;
		return -1;
	}
	return p[1].revents != 0;
}

static int
modifiers(int n)
{
	n = n > 0 ? n - 1 : 0;
	return (n & 1 ? KEY_SHIFT : 0) | (n & 2 ? KEY_ALT : 0) |
	    (n & 4 ? KEY_CTRL : 0);
}

/* "ESC [ 1 ; 5 C" and the like. in[0] and in[1] are ESC and [. */
static int
read_csi(void)
{
	static const struct {
		int number, key;
	} tilde[] = {
		{ 1, KEY_HOME }, { 2, KEY_INSERT }, { 3, KEY_DELETE },
		{ 4, KEY_END }, { 5, KEY_PAGE_UP }, { 6, KEY_PAGE_DOWN },
		{ 7, KEY_HOME }, { 8, KEY_END }, { 11, KEY_F1 },
		{ 12, KEY_F1 + 1 }, { 13, KEY_F1 + 2 }, { 14, KEY_F1 + 3 },
		{ 15, KEY_F1 + 4 }, { 17, KEY_F1 + 5 }, { 18, KEY_F1 + 6 },
		{ 19, KEY_F1 + 7 }, { 20, KEY_F1 + 8 }, { 21, KEY_F1 + 9 },
		{ 23, KEY_F1 + 10 }, { 24, KEY_F1 + 11 },
		{ 200, KEY_PASTE }, { 201, KEY_PASTE_END },
	};
	int arg[4] = { 0 }, n = 0, mod, at_mouse;
	size_t i = 2;

	for (;; i++) {
		if (i >= sizeof(in) || !fill(i + 1, 50)) {
			use(in_len);
			return KEY_NONE;
		}
		if (in[i] >= '0' && in[i] <= '9') {
			if (arg[n] < 10000)
				arg[n] = arg[n] * 10 + in[i] - '0';
		} else if (in[i] == ';') {
			if (n < 3)
				n++;
		} else if (in[i] >= 0x40 && in[i] <= 0x7e)
			break;
	}
	i = in[i] == '[' && i == 2 && fill(4, 50) ? 3 : i;
	n = in[i];
	at_mouse = in[2] == '<';
	use(i + 1);
	if (at_mouse)
		return (arg[0] & ~28) == 64 ? KEY_WHEEL_UP : (arg[0] & ~28) == 65 ?
		    KEY_WHEEL_DOWN : KEY_NONE;
	mod = modifiers(arg[1]);
	switch (n) {
	case 'A': return KEY_UP | mod;
	case 'B': return KEY_DOWN | mod;
	case 'C': return KEY_RIGHT | mod;
	case 'D': return KEY_LEFT | mod;
	case 'H': return KEY_HOME | mod;
	case 'F': return KEY_END | mod;
	case 'Z': return KEY_BACKTAB;
	/* On the FreeBSD console's older settings M is F1 and so on. */
	case 'P': case 'Q': case 'R': case 'S':
		return (KEY_F1 + n - 'P') | mod;
	case '~':
		for (size_t k = 0; k < sizeof(tilde) / sizeof(*tilde); k++)
			if (tilde[k].number == arg[0])
				return tilde[k].key | mod;
	}
	return KEY_NONE;
}

int
term_key(int ms, int other)
{
	uint32_t c;
	int width;
	size_t n;

	term_flush();
	while (!in_len) {
		struct pollfd p[2] = { { .fd = tty, .events = POLLIN },
		    { .fd = other, .events = POLLIN } };
		int got;

		if (dying)
			return KEY_HANGUP;
		if (resized) {
			resized = 0;
			get_size();
			return KEY_RESIZE;
		}
		got = poll(p, other >= 0 ? 2 : 1, ms);
		if (got < 0 && errno != EINTR)
			return KEY_HANGUP;
		if (got == 0)
			return KEY_NONE;
		if (got < 0)
			continue;
		if (p[0].revents)
			(void)fill(1, 0);
		else if (other >= 0 && p[1].revents)
			return KEY_INPUT;
	}

	if (in[0] != '\033') {
		if (in[0] >= 0xc0)
			(void)fill(in[0] < 0xe0 ? 2 : in[0] < 0xf0 ? 3 : 4, 50);
		n = utf8_read((const char *)in, in_len, &c, &width);
		use(n);
		return c == UTF8_BAD ? KEY_NONE : (int)c;
	}

	/* An escape by itself is the Escape key. */
	if (!fill(2, 50)) {
		use(1);
		return '\033';
	}
	if (in[1] == '[')
		return read_csi();
	if (in[1] == 'O' && fill(3, 50)) {
		int k = in[2];

		use(3);
		switch (k) {
		case 'A': return KEY_UP;
		case 'B': return KEY_DOWN;
		case 'C': return KEY_RIGHT;
		case 'D': return KEY_LEFT;
		case 'H': return KEY_HOME;
		case 'F': return KEY_END;
		case 'M': return '\r';
		case 'P': case 'Q': case 'R': case 'S':
			return KEY_F1 + k - 'P';
		}
		return KEY_NONE;
	}
	if (in[1] == '\033') {
		use(1);
		return '\033';
	}
	c = in[1];
	use(2);
	return (int)c | KEY_ALT;
}

int
term_ask(const char *question, char *buf, size_t size)
{
	return term_ask_past(question, buf, size, NULL);
}

static void
past_add(struct term_past *past, const char *s)
{
	int last = (int)(sizeof(past->text) / sizeof(*past->text)) - 1, i;
	char *copy;

	if (!past || !*s || !(copy = strdup(s)))
		return;
	for (i = 0; i < past->count && strcmp(past->text[i], s); i++)
		;
	if (i == past->count && i <= last)
		past->count++;
	if (i > last)
		i = last;
	free(past->text[i]);
	memmove(past->text + 1, past->text, (size_t)i * sizeof(*past->text));
	past->text[0] = copy;
}

int
term_ask_past(const char *question, char *buf, size_t size, struct term_past *past)
{
	int back = -1;
	size_t len = strlen(buf);
	int fresh = len > 0;	/* The first key typed replaces what was there. */

	for (;;) {
		size_t from = 0, n;
		uint32_t c;
		int key, w, used = 0, room;

		/* Show the end of it, if it doesn't all fit. */
		room = term_cols - (int)strlen(question) - 2;
		for (size_t i = 0; i < len; i += n) {
			n = utf8_read(buf + i, len - i, &c, &w);
			used += w;
		}
		while (used > room && from < len) {
			from += utf8_read(buf + from, len - from, &c, &w);
			used -= w;
		}
		term_printf("\033[%d;1H\033[m\033[K", term_rows);
		term_puts(question);
		if (fresh)
			term_puts("\033[7m");
		term_put(buf + from, len - from);
		term_puts("\033[m\033[?25h");

		key = term_key(-1, -1);
		switch (key) {
		case '\r':
		case '\n':
			past_add(past, buf);
			return 1;
		case KEY_UP:
		case KEY_DOWN:
			if (!past || (key == KEY_UP ? back + 1 >= past->count :
			    back < 0))
				continue;
			back += key == KEY_UP ? 1 : -1;
			(void)strlcpy(buf, back < 0 ? "" : past->text[back], size);
			len = strlen(buf);
			break;
		case '\033':
		case CTRL_KEY('c'):
		case CTRL_KEY('g'):
		case CTRL_KEY('q'):
		case KEY_HANGUP:
			return 0;
		case CTRL_KEY('u'):
			len = 0;
			break;
		case CTRL_KEY('h'):
		case 0x7f:
			if (fresh)
				len = 0;
			else if (!len)
				return 0;
			while (len && (buf[--len] & 0xc0) == 0x80)
				;
			break;
		case KEY_RIGHT:
		case KEY_END:
			break;
		default:
			if (key < ' ' || key >= 0x110000)
				continue;
			if (fresh)
				len = 0;
			if (len + 4 < size)
				len += utf8_write(buf + len, (uint32_t)key);
		}
		buf[len] = '\0';
		fresh = 0;
	}
}
