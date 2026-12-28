/* SPDX-License-Identifier: 0BSD */
/*
 * bpager: read text a screen at a time.
 *
 * Input is kept in memory and read only as far as needed, so the start of an
 * endless pipe shows up at once. Bold and underline from manual pages, and
 * colours, are understood and drawn afresh; any other control character is shown
 * and not sent to the terminal.
 */
#include <sys/stat.h>
#include <sys/wait.h>

#include <ctype.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <regex.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "term.h"

enum { BOLD = 1, UNDERLINE = 2, REVERSE = 4, ITALIC = 8, DIM = 16, MATCH = 32 };

struct style {
	int flags;
	int fg, bg;	/* -1, 0 to 255, or 0x1000000 | rgb. */
};

struct glyph {
	size_t at, len;		/* Where in shape.text. */
	int width;
	struct style style;
};

/* A line, worked out into what is seen. */
struct shape {
	char *text;
	size_t len, text_cap;
	struct glyph *g;
	size_t n, cap;
	size_t *row;		/* The first glyph of each row on the screen. */
	size_t rows, row_cap;
};

static struct {
	int numbers, chop, quit_if_short, same_screen, squeeze;
} opt;

/* The file. */
static char **names;
static int name_count, name_now;
static const char *name;
static int fd = -1, at_end, is_file;
static char *data;
static size_t data_len, data_cap;
static struct line {
	size_t at, number;
} *lines;
static size_t nlines, lines_cap;
static size_t scanned, last_number;
static int last_blank;
static int partial;		/* The last line had no end when it was added. */

/* The view. */
static size_t top, top_row;
static int shift;
static char message[256];
static struct shape shape;

static char pattern[256];
static regex_t regex;
static int have_regex, backwards, highlight;

static void *
grow(void *p, size_t *cap, size_t need, size_t size)
{
	if (need <= *cap)
		return p;
	*cap = need * 2;
	if (!(p = reallocarray(p, *cap, size)))
		err(1, NULL);
	return p;
}

/* Reading. */

static void
add_line(size_t at, size_t end)
{
	int blank = at == end;

	last_number++;
	if (opt.squeeze && blank && last_blank)
		return;
	last_blank = blank;
	lines = grow(lines, &lines_cap, nlines + 2, sizeof(*lines));
	lines[nlines].at = at;
	lines[nlines++].number = last_number;
}

/* Reads some more. Returns 0 when there is nothing for now. */
static int
read_more(void)
{
	static size_t start;	/* Of the line that has no end yet. */
	ssize_t n;
	char *nl;

	if (scanned == 0)
		start = 0;
	data = grow(data, &data_cap, data_len + 65536, 1);
	while ((n = read(fd, data + data_len, 65536)) < 0 && errno == EINTR)
		;
	if (n < 0) {
		snprintf(message, sizeof(message), "%s: %s", name,
		    strerror(errno));
		n = 0;
	}
	if (n == 0) {
		if (!partial && start < data_len) {
			add_line(start, data_len);
			partial = 1;
		}
		at_end = 1;
		return 0;
	}
	if (partial) {			/* There was more of it after all. */
		partial = 0;
		nlines--;
		last_number--;
	}
	data_len += (size_t)n;
	while ((nl = memchr(data + scanned, '\n', data_len - scanned))) {
		scanned = (size_t)(nl - data) + 1;
		add_line(start, scanned - 1);
		start = scanned;
	}
	scanned = data_len;
	return 1;
}

static size_t
line_end(size_t i)
{
	char *nl = memchr(data + lines[i].at, '\n', data_len - lines[i].at);

	return nl ? (size_t)(nl - data) : data_len;
}

/* Reads until there are more than n lines. ^C interrupts it. */
static int
want_lines(size_t n)
{
	while (nlines <= n && !at_end) {
		int ready = term_wait(is_file ? 0 : 200, fd);

		if (ready < 0) {
			snprintf(message, sizeof(message), "stopped reading");
			return 0;
		}
		if (ready || is_file)
			(void)read_more();
	}
	return 1;
}

/* From bytes to glyphs. */

static void
add_glyph(struct shape *s, const char *p, size_t n, int width, struct style st)
{
	s->text = grow(s->text, &s->text_cap, s->len + n + 1, 1);
	memcpy(s->text + s->len, p, n);
	if (!width && s->n)		/* An accent for the one before it. */
		s->g[s->n - 1].len += n;
	else {
		s->g = grow(s->g, &s->cap, s->n + 1, sizeof(*s->g));
		s->g[s->n++] = (struct glyph){ s->len, n, width, st };
	}
	s->len += n;
	s->text[s->len] = '\0';
}

/* The numbers of "ESC [ 1 ; 31 m" change st. */
static void
apply_sgr(struct style *st, const char *p, const char *end)
{
	int arg[32] = { 0 }, n = 1;

	for (; p < end; p++) {
		if (isdigit((unsigned char)*p)) {
			if (arg[n - 1] < 10000)
				arg[n - 1] = arg[n - 1] * 10 + *p - '0';
		} else if (n < 32)
			n++;
	}
	for (int i = 0; i < n; i++) {
		int a = arg[i], *color = a < 40 ? &st->fg : &st->bg;

		if (a == 0)
			*st = (struct style){ 0, -1, -1 };
		else if (a == 1)
			st->flags |= BOLD;
		else if (a == 2)
			st->flags |= DIM;
		else if (a == 3)
			st->flags |= ITALIC;
		else if (a == 4)
			st->flags |= UNDERLINE;
		else if (a == 7)
			st->flags |= REVERSE;
		else if (a == 22)
			st->flags &= ~(BOLD | DIM);
		else if (a == 23)
			st->flags &= ~ITALIC;
		else if (a == 24)
			st->flags &= ~UNDERLINE;
		else if (a == 27)
			st->flags &= ~REVERSE;
		else if ((a >= 30 && a <= 37) || (a >= 40 && a <= 47))
			*color = a % 10;
		else if (a == 39 || a == 49)
			*color = -1;
		else if (a >= 90 && a <= 97)
			st->fg = a - 90 + 8;
		else if (a >= 100 && a <= 107)
			st->bg = a - 100 + 8;
		else if ((a == 38 || a == 48) && i + 2 < n && arg[i + 1] == 5) {
			*color = arg[i + 2] & 255;
			i += 2;
		} else if ((a == 38 || a == 48) && i + 4 < n &&
		    arg[i + 1] == 2) {
			*color = 0x1000000 | (arg[i + 2] & 255) << 16 |
			    (arg[i + 3] & 255) << 8 | (arg[i + 4] & 255);
			i += 4;
		}
	}
}

/* Returns the length of an escape sequence at p that is understood, or 0. */
static size_t
escape(const char *p, size_t n, struct style *st)
{
	size_t i;

	if (n < 3)
		return 0;
	if (p[1] == '[') {
		for (i = 2; i < n && (isdigit((unsigned char)p[i]) ||
		    p[i] == ';' || p[i] == ':'); i++)
			;
		if (i < n && p[i] == 'm') {
			apply_sgr(st, p + 2, p + i);
			return i + 1;
		}
		/* "Erase to the end of the line" goes with colours. */
		return i < n && p[i] == 'K' ? i + 1 : 0;
	}
	if (p[1] == ']' && p[2] == '8')		/* A link; its text follows. */
		for (i = 3; i < n; i++) {
			if (p[i] == '\a')
				return i + 1;
			if (p[i] == '\033' && i + 1 < n && p[i + 1] == '\\')
				return i + 2;
		}
	return 0;
}

static void
shape_line(struct shape *s, size_t index)
{
	const char *p = data + lines[index].at;
	size_t n = line_end(index) - lines[index].at, k;
	struct style st = { 0, -1, -1 };
	int column = 0, room, w;
	uint32_t c;

	s->len = s->n = s->rows = 0;
	s->text = grow(s->text, &s->text_cap, 1, 1);
	s->text[0] = '\0';
	if (n && p[n - 1] == '\r')
		n--;
	for (; n; p += k, n -= k) {
		struct style now = st;
		size_t k2;
		uint32_t c2;
		int w2;

		if (*p == '\033' && (k = escape(p, n, &st)))
			continue;
		k = utf8_read(p, n, &c, &w);
		if (c == '\t') {
			do {
				add_glyph(s, " ", 1, 1, now);
			} while (++column % 8);
			continue;
		}
		/* "x\bx" is a bold x, and "_\bx" an underlined one. */
		while (n > k + 1 && p[k] == '\b' && c >= ' ') {
			k2 = utf8_read(p + k + 1, n - k - 1, &c2, &w2);
			if (c2 < ' ' || c2 == UTF8_BAD)
				break;
			if (c == c2)
				now.flags |= BOLD;
			else if (c == '_' || c2 == '_')
				now.flags |= UNDERLINE;
			if (c2 == '_' && c != '_') {
				/* Keep the letter, and skip the underscore. */
				add_glyph(s, p, k, w, now);
				column += w;
				k += 1 + k2;
				goto next;
			}
			p += k + 1;
			n -= k + 1;
			k = k2;
			c = c2;
			w = w2;
		}
		if (c == UTF8_BAD || c < ' ' || c == 0x7f) {
			char text[8];
			int len = c == UTF8_BAD ?
			    snprintf(text, sizeof(text), "<%02X>",
			    (unsigned char)*p) :
			    snprintf(text, sizeof(text), "^%c", (int)c ^ 0x40);

			now.flags |= REVERSE;
			for (int i = 0; i < len; i++)
				add_glyph(s, text + i, 1, 1, now);
			column += len;
		} else {
			add_glyph(s, p, k, w, now);
			column += w;
		}
next:		;
	}

	/* Split it into rows. */
	room = term_cols - (opt.numbers ? 8 : 0);
	if (room < 2)
		room = 2;
	s->row = grow(s->row, &s->row_cap, 1, sizeof(*s->row));
	s->row[s->rows++] = 0;
	column = 0;
	for (size_t i = 0; i < s->n && !opt.chop; i++) {
		if (column + s->g[i].width > room) {
			s->row = grow(s->row, &s->row_cap, s->rows + 1,
			    sizeof(*s->row));
			s->row[s->rows++] = i;
			column = 0;
		}
		column += s->g[i].width;
	}

	if (have_regex && highlight && s->n) {
		size_t from = 0, g = 0;
		regmatch_t m;

		while (from <= s->len && !regexec(&regex, s->text + from, 1, &m,
		    from ? REG_NOTBOL : 0)) {
			size_t a = from + (size_t)m.rm_so;
			size_t b = from + (size_t)m.rm_eo;

			while (g < s->n && s->g[g].at + s->g[g].len <= a)
				g++;
			for (; g < s->n && s->g[g].at < b; g++)
				s->g[g].style.flags |= MATCH;
			from = b > a ? b : b + 1;
		}
	}
}

/* Drawing. */

static void
put_color(int color, int base)
{
	if (color >= 0x1000000)
		term_printf(";%d;2;%d;%d;%d", base + 8, color >> 16 & 255,
		    color >> 8 & 255, color & 255);
	else if (color >= 16)
		term_printf(";%d;5;%d", base + 8, color);
	else if (color >= 8)
		term_printf(";%d", base + 60 + color - 8);
	else if (color >= 0)
		term_printf(";%d", base + color);
}

static void
put_style(const struct style *st)
{
	term_puts("\033[0");
	if (st->flags & BOLD)
		term_puts(";1");
	if (st->flags & DIM)
		term_puts(";2");
	if (st->flags & ITALIC)
		term_puts(";3");
	if (st->flags & UNDERLINE)
		term_puts(";4");
	/* A match in reversed text has to stand out as well. */
	if (!(st->flags & REVERSE) != !(st->flags & MATCH))
		term_puts(";7");
	put_color(st->fg, 30);
	put_color(st->bg, 40);
	term_puts("m");
}

static void
draw_row(const struct shape *s, size_t row)
{
	size_t i = s->row[row], end = row + 1 < s->rows ? s->row[row + 1] : s->n;
	int room = term_cols - (opt.numbers ? 8 : 0), column = 0;
	struct style last = { 0, -1, -1 };

	if (opt.chop) {
		int skip = 0;

		while (i < end && skip < shift)
			skip += s->g[i++].width;
	}
	for (; i < end; i++) {
		const struct glyph *g = &s->g[i];

		if (column + g->width > room)
			break;
		if (g->style.flags != last.flags || g->style.fg != last.fg ||
		    g->style.bg != last.bg) {
			put_style(&g->style);
			last = g->style;
		}
		term_put(s->text + g->at, g->len);
		column += g->width;
	}
	term_puts("\033[m");
}

/* Whether the end of the file is on the screen; set by draw. */
static int end_visible;

static void
draw(void)
{
	int text_rows = term_rows - 1, used = 0;
	size_t i = top, row = top_row;
	char status[600];
	int len, w;
	uint32_t c;

	term_puts("\033[?25l\033[H");
	end_visible = 0;
	while (used < text_rows && i < nlines) {
		shape_line(&shape, i);
		for (; row < shape.rows && used < text_rows; row++, used++) {
			term_printf("\033[%d;1H", used + 1);
			if (opt.numbers) {
				if (row)
					term_puts("        ");
				else
					term_printf("\033[2m%7zu\033[m ",
					    lines[i].number);
			}
			draw_row(&shape, row);
			term_puts("\033[K");
		}
		if (row < shape.rows)
			break;
		row = 0;
		i++;
	}
	if (i == nlines && at_end)
		end_visible = 1;
	for (; used < text_rows; used++)
		term_printf("\033[%d;1H\033[2m~\033[m\033[K", used + 1);

	if (*message)
		(void)snprintf(status, sizeof(status), "%s", message);
	else {
		/* Of a long path, the end says most. */
		int half = term_cols / 3, long_name = (int)strlen(name);

		len = snprintf(status, sizeof(status), "%s%.200s",
		    long_name > half ? "..." : "",
		    name + (long_name > half ? long_name - half : 0));
		if (name_count > 1)
			len += snprintf(status + len, sizeof(status) -
			    (size_t)len, " (%d of %d)", name_now + 1, name_count);
		if (nlines)
			len += snprintf(status + len, sizeof(status) -
			    (size_t)len, "  line %zu", lines[top].number);
		if (end_visible)
			len += snprintf(status + len, sizeof(status) -
			    (size_t)len, "  (end)");
		else if (at_end)
			len += snprintf(status + len, sizeof(status) -
			    (size_t)len, " of %zu  %zu%%", last_number,
			    (i < nlines ? lines[i].at : data_len) * 100 /
			    (data_len ? data_len : 1));
		snprintf(status + len, sizeof(status) - (size_t)len,
		    "  h: help  q: quit");
	}
	term_printf("\033[%d;1H\033[7m", term_rows);
	used = 0;
	for (const char *p = status; *p;) {
		size_t n = utf8_read(p, strlen(p), &c, &w);

		if (used + w >= term_cols)
			break;
		if (c == UTF8_BAD || c < ' ' || c == 0x7f)
			term_puts("?");
		else
			term_put(p, n);
		used += w;
		p += n;
	}
	term_puts("\033[m\033[K");
}

/* Moving. */

/* Moves the view by whole rows. Returns how many it could. */
static size_t
move_down(size_t n)
{
	size_t moved = 0;

	while (moved < n) {
		if (!want_lines(top + 1) && top + 1 >= nlines)
			break;
		if (top >= nlines)
			break;
		shape_line(&shape, top);
		if (top_row + 1 < shape.rows)
			top_row++;
		else if (top + 1 < nlines) {
			top++;
			top_row = 0;
		} else
			break;
		moved++;
	}
	return moved;
}

static void
move_up(size_t n)
{
	while (n--) {
		if (top_row)
			top_row--;
		else if (top) {
			shape_line(&shape, --top);
			top_row = shape.rows - 1;
		} else
			break;
	}
}

/* Puts the last line at the bottom of the screen. */
static void
go_to_end(void)
{
	size_t room = (size_t)term_rows - 1;

	if (!nlines)
		return;
	top = nlines - 1;
	shape_line(&shape, top);
	top_row = shape.rows - 1;
	move_up(room > 1 ? room - 1 : 0);
}

/* Moves down, but not past the point where the last line is at the bottom. */
static void
scroll_down(size_t n)
{
	size_t end_top, end_row, old_top = top, old_row = top_row;

	if (end_visible) {
		if (name_now + 1 < name_count)
			snprintf(message, sizeof(message),
			    "(end)  :n goes to the next file");
		return;
	}
	(void)move_down(n);
	(void)want_lines(top + (size_t)term_rows);
	if (!at_end || top + (size_t)term_rows < nlines)
		return;
	end_top = top;
	end_row = top_row;
	go_to_end();
	if (top > end_top || (top == end_top && top_row > end_row)) {
		top = end_top;		/* Not that far yet. */
		top_row = end_row;
	} else if (top < old_top || (top == old_top && top_row < old_row)) {
		top = old_top;
		top_row = old_row;
	}
}

static void
go_to_line(size_t number)
{
	size_t i;

	(void)want_lines(number);
	for (i = 0; i + 1 < nlines && lines[i].number < number; i++)
		;
	top = i;
	top_row = 0;
	if (nlines && number > last_number)
		snprintf(message, sizeof(message), "there are only %zu lines",
		    last_number);
}

/* Searching. */

static int
set_pattern(const char *text)
{
	int flags = REG_EXTENDED | REG_ICASE, e;
	regex_t new;

	/* A capital letter means that case matters. */
	for (const char *p = text; *p; p++)
		if (isupper((unsigned char)*p))
			flags &= ~REG_ICASE;
	if ((e = regcomp(&new, text, flags))) {
		(void)regerror(e, &new, message, sizeof(message));
		return 0;
	}
	if (have_regex)
		regfree(&regex);
	regex = new;
	have_regex = highlight = 1;
	return 1;
}

static void
search(int up, int from_top)
{
	size_t i = top;

	if (!have_regex) {
		snprintf(message, sizeof(message),
		    "nothing to search for yet: type / first");
		return;
	}
	highlight = 0;		/* Don't spend time on it while looking. */
	for (int first = 1;; first = 0) {
		if (!(first && from_top)) {
			if (up && i-- == 0)
				break;
			if (!up)
				i++;
		}
		if (!want_lines(i) || i >= nlines)
			break;
		shape_line(&shape, i);
		if (!regexec(&regex, shape.text, 0, NULL, 0)) {
			top = i;
			top_row = 0;
			highlight = 1;
			return;
		}
	}
	highlight = 1;
	if (!*message)
		snprintf(message, sizeof(message), "not found: %.200s", pattern);
}

static void
ask_search(int up)
{
	char text[sizeof(pattern)] = "";

	if (!term_ask(up ? "Search up: " : "Search: ", text, sizeof(text)))
		return;
	backwards = up;
	if (*text) {
		if (!set_pattern(text))
			return;
		strlcpy(pattern, text, sizeof(pattern));
	}
	search(up, !up && *text);
}

/* Files. */

/* Opens file number i of the arguments. */
static int
open_file(int i)
{
	const char *path = name_count ? names[i] : "-";
	struct stat st;
	int new;

	if (!strcmp(path, "-"))
		new = STDIN_FILENO;
	else if ((new = open(path, O_RDONLY | O_CLOEXEC)) < 0) {
		snprintf(message, sizeof(message), "%s: %s", path,
		    strerror(errno));
		return 0;
	}
	if (fstat(new, &st) || S_ISDIR(st.st_mode)) {
		snprintf(message, sizeof(message), "%s: is a directory", path);
		if (new != STDIN_FILENO)
			close(new);
		return 0;
	}
	if (fd > STDIN_FILENO)
		close(fd);
	fd = new;
	is_file = S_ISREG(st.st_mode);
	name = strcmp(path, "-") ? path : "standard input";
	name_now = i;
	data_len = nlines = scanned = last_number = 0;
	top = top_row = 0;
	shift = at_end = last_blank = partial = 0;
	return 1;
}

static void
next_file(int step)
{
	int i = name_now + step;

	if (i < 0 || i >= name_count)
		snprintf(message, sizeof(message), "there is no %s file",
		    step > 0 ? "next" : "previous");
	else
		(void)open_file(i);
}

/* Waits for the file to grow and shows the end of it, until a key is pressed. */
static void
follow(void)
{
	for (;;) {
		int key, grew = 0;

		if (is_file)
			at_end = 0;
		while (!at_end && (is_file || term_key(0, fd) == KEY_INPUT) &&
		    read_more())
			grew = 1;
		(void)grew;
		go_to_end();
		snprintf(message, sizeof(message),
		    "%s  waiting for more; press a key to stop",
		    name + (strlen(name) > 200 ? strlen(name) - 200 : 0));
		draw();
		key = term_key(is_file ? 250 : -1, is_file || at_end ? -1 : fd);
		if (key != KEY_NONE && key != KEY_INPUT && key != KEY_RESIZE)
			break;
	}
	*message = '\0';
}

static void
help(void)
{
	static const char *const text[] = {
		"  Space, PgDn, f    a screen down",
		"  b, PgUp           a screen up",
		"  d, u              half a screen down, up",
		"  j, k, arrows      a row down, up",
		"  g, Home           the start",
		"  G, End            the end",
		"  42g               line 42",
		"  50%               halfway",
		"",
		"  /, ?              search down, up",
		"  n, N              the next match, the previous one",
		"",
		"  S                 cut long lines off, or don't",
		"  Left, Right       move sideways when they are cut off",
		"  #                 line numbers on or off",
		"  F                 wait for more, as tail -f does",
		"  :n, :p            the next file, the previous one",
		"  v                 open the file in $EDITOR",
		"  q                 quit",
	};
	int rows = (int)(sizeof(text) / sizeof(*text));

	term_puts("\033[?25l\033[m\033[2J");
	for (int i = 0; i < rows && i < term_rows - 2; i++)
		term_printf("\033[%d;1H%s", i + 1, text[i]);
	term_printf("\033[%d;1H\033[7m press a key to go back \033[m",
	    term_rows);
	(void)term_key(-1, -1);
}

static void
edit(void)
{
	const char *editor = getenv("VISUAL");
	char command[64], line[32];

	if (!is_file || !strcmp(name, "standard input")) {
		snprintf(message, sizeof(message), "this isn't a file");
		return;
	}
	if (!editor || !*editor)
		editor = getenv("EDITOR");
	if (!editor || !*editor)
		editor = "bedit";
	snprintf(line, sizeof(line), "+%zu", nlines ? lines[top].number : 1);
	/* The shell splits $EDITOR; the rest reaches it as arguments. */
	setenv("BPAGER_EDITOR", editor, 1);
	strlcpy(command, "eval \"$BPAGER_EDITOR\" '\"$@\"'", sizeof(command));
	term_close();
	{
		pid_t pid = fork();
		int status;

		if (!pid) {
			execl("/bin/sh", "sh", "-c", command, "sh", line, name,
			    (char *)NULL);
			_exit(127);
		}
		while (pid > 0 && waitpid(pid, &status, 0) < 0 && errno == EINTR)
			;
	}
	term_open(!opt.same_screen);
	{
		size_t number = nlines ? lines[top].number : 1;

		if (open_file(name_now))
			go_to_line(number);
	}
}

static void
suspend(void)
{
	term_close();
	kill(0, SIGTSTP);
	term_open(!opt.same_screen);
}

static int
run(void)
{
	size_t count = 0;	/* Digits typed before a command. */

	for (;;) {
		size_t page = term_rows > 2 ? (size_t)term_rows - 2 : 1;
		int key, waiting, keep = 0;

		/* Read what the screen needs, without ignoring the keyboard. */
		waiting = !at_end && nlines <= top + (size_t)term_rows;
		if (waiting && is_file) {
			(void)read_more();
			continue;
		}
		if (count)
			snprintf(message, sizeof(message), ":%zu", count);
		draw();
		key = term_key(-1, waiting ? fd : -1);
		if (key == KEY_INPUT) {
			(void)read_more();
			continue;
		}
		*message = '\0';
		switch (key) {
		case 'q':
		case 'Q':
		case CTRL_KEY('c'):
			return 0;
		case KEY_HANGUP:
			return 1;
		case ' ':
		case 'f':
		case CTRL_KEY('f'):
		case KEY_PAGE_DOWN:
			scroll_down(page);
			break;
		case 'b':
		case CTRL_KEY('b'):
		case KEY_PAGE_UP:
			move_up(page);
			break;
		case 'd':
		case CTRL_KEY('d'):
			scroll_down(page / 2 + 1);
			break;
		case 'u':
		case CTRL_KEY('u'):
			move_up(page / 2 + 1);
			break;
		case 'j':
		case 'e':
		case '\r':
		case '\n':
		case KEY_DOWN:
			scroll_down(count ? count : 1);
			break;
		case 'k':
		case 'y':
		case KEY_UP:
			move_up(count ? count : 1);
			break;
		case 'g':
		case '<':
		case KEY_HOME:
			go_to_line(count ? count : 1);
			break;
		case 'G':
		case '>':
		case KEY_END:
			if (count)
				go_to_line(count);
			else {
				(void)want_lines(SIZE_MAX);
				go_to_end();
			}
			break;
		case '%':
			(void)want_lines(SIZE_MAX);
			if (nlines) {
				top = (nlines - 1) * (count < 100 ? count : 100) /
				    100;
				top_row = 0;
			}
			break;
		case '/':
			ask_search(0);
			break;
		case '?':
			ask_search(1);
			break;
		case 'n':
			search(backwards, 0);
			break;
		case 'N':
			search(!backwards, 0);
			break;
		case 'S':
			opt.chop = !opt.chop;
			shift = 0;
			top_row = 0;
			break;
		case KEY_RIGHT:
		case KEY_LEFT:
			if (!opt.chop) {
				opt.chop = 1;
				top_row = 0;
			}
			shift += (key == KEY_RIGHT ? 1 : -1) * (term_cols / 2);
			if (shift < 0)
				shift = 0;
			break;
		case '#':
			opt.numbers = !opt.numbers;
			top_row = 0;
			break;
		case 'F':
			follow();
			break;
		case 'v':
			edit();
			break;
		case 'h':
		case 'H':
		case KEY_F1:
			help();
			break;
		case ':':
			snprintf(message, sizeof(message),
			    ":  n: next file  p: previous file  q: quit");
			draw();
			key = term_key(-1, -1);
			*message = '\0';
			switch (key) {
			case 'n': next_file(1); break;
			case 'p': next_file(-1); break;
			case 'q': return 0;
			}
			break;
		case CTRL_KEY('z'):
			suspend();
			break;
		case CTRL_KEY('l'):
		case 'r':
			term_puts("\033[2J");
			break;
		case KEY_RESIZE:
			top_row = 0;
			term_puts("\033[2J");
			keep = 1;
			break;
		case KEY_NONE:
			keep = 1;
			break;
		default:
			if (key >= '0' && key <= '9' && count < 100000000) {
				count = count * 10 + (size_t)(key - '0');
				keep = 1;
			}
		}
		if (!keep)
			count = 0;
	}
}

/* Whether everything fits on the screen, with room for the next prompt. */
static int
is_short(void)
{
	size_t used = 0;

	for (size_t i = 0; i < nlines && used < (size_t)term_rows; i++) {
		shape_line(&shape, i);
		used += shape.rows;
	}
	return at_end && used < (size_t)term_rows;
}

static int
print_all(void)
{
	term_close();
	for (size_t i = 0; i < nlines; i++) {
		fwrite(data + lines[i].at, line_end(i) - lines[i].at, 1, stdout);
		putchar('\n');
	}
	return 0;
}

/* When the output isn't a terminal, the text just goes through. */
static int
copy_all(void)
{
	int status = 0;

	for (int i = 0; i == 0 || i < name_count; i++) {
		size_t done = 0;

		if (!open_file(i)) {
			warnx("%s", message);
			status = 1;
			continue;
		}
		do {
			if (opt.squeeze) {
				(void)read_more();
				continue;
			}
			done = data_len;
			(void)read_more();
			fwrite(data + done, data_len - done, 1, stdout);
			data_len = scanned = nlines = 0;
		} while (!at_end);
		for (size_t j = 0; opt.squeeze && j < nlines; j++) {
			size_t end = line_end(j);

			if (end < data_len)
				end++;
			fwrite(data + lines[j].at, end - lines[j].at, 1, stdout);
		}
	}
	if (fflush(stdout))
		err(1, "stdout");
	return status;
}

static _Noreturn void
usage(void)
{
	fprintf(stderr,
	    "usage: bpager [-FNSsX] [+line | +/pattern] [file ...]\n");
	exit(1);
}

int
main(int argc, char **argv)
{
	const char *start = NULL;
	int ch, i;

	/* "+42" can stand before the options as well as after them. */
	for (;;) {
		while (argc > 1 && argv[1][0] == '+') {
			start = argv[1] + 1;
			argv++;
			argc--;
		}
		if ((ch = getopt(argc, argv, "+FNRSsX")) == -1)
			break;
		switch (ch) {
		case 'F': opt.quit_if_short = 1; break;
		case 'N': opt.numbers = 1; break;
		case 'R': break;	/* Colours are always understood. */
		case 'S': opt.chop = 1; break;
		case 's': opt.squeeze = 1; break;
		case 'X': opt.same_screen = 1; break;
		default: usage();
		}
	}
	argv += optind;
	argc -= optind;
	if (argc && **argv == '+') {
		start = *argv++ + 1;
		argc--;
	}
	names = argv;
	name_count = argc;
	if (!argc && isatty(STDIN_FILENO))
		usage();
	if (!isatty(STDOUT_FILENO))
		return copy_all();

	for (i = 0; !open_file(i); i++) {
		warnx("%s", message);
		if (i + 1 >= name_count)
			return 1;
	}
	*message = '\0';

	if (opt.quit_if_short) {
		/* On the ordinary screen, until it's known to be too long. */
		term_open(0);
		if (want_lines((size_t)term_rows) && is_short())
			return print_all();
		term_close();
	}
	term_open(!opt.same_screen);
	if (start) {
		if (*start == '/') {
			strlcpy(pattern, start + 1, sizeof(pattern));
			if (set_pattern(pattern))
				search(0, 1);
		} else
			go_to_line(strtoul(start, NULL, 10));
	}
	return run();
}
