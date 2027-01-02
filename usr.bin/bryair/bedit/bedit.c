/* SPDX-License-Identifier: 0BSD */
/*
 * bedit: a text editor with the keys that desktop programs use.
 *
 * The text is an array of lines. Every change goes through insert() and
 * delete(), which keep a record of it, and undo is that record played backwards.
 * What was in the file and isn't touched is written back byte for byte.
 */
#include <sys/stat.h>

#include <ctype.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "term.h"

struct line {
	char *s;
	size_t n, cap;
};

struct pos {
	size_t row, col;	/* col counts bytes. */
};

/* One change: text was put in at a, or taken out from there. */
struct change {
	int inserted;
	struct pos a, b;	/* b is the end of the text while it is in. */
	char *text;
	size_t len;
	unsigned group;		/* Those of one command are undone together. */
	struct pos cursor;	/* Where the cursor was before. */
};

static struct line *lines;
static size_t nlines, lines_cap;

static struct change *changes;
static size_t nchanges, changes_cap;
static size_t done;		/* How many are in effect; the rest is redo. */
static size_t saved = 0;	/* What done was when the file was saved. */
static unsigned group;

static struct pos cur, mark;
static int marking;		/* Text from mark to cur is selected. */
static int want = -1;		/* The column that Up and Down aim for. */

static size_t top;
static int left;		/* The first column on the screen. */
static int tab_width = 8, numbers;
static char message[512];

static char *clip;
static size_t clip_len;
static char needle[256], replacement[256];

static char *path;		/* Null if there is no name yet. */
static int read_only, crlf;
static struct stat on_disk;	/* As of when it was read or written. */
static int have_disk;

static void *
grow(void *p, size_t *cap, size_t need, size_t size)
{
	if (need <= *cap)
		return p;
	*cap = need + need / 2 + 16;
	if (!(p = reallocarray(p, *cap, size)))
		err(1, NULL);
	return p;
}

static int
before(struct pos a, struct pos b)
{
	return a.row != b.row ? a.row < b.row : a.col < b.col;
}

static int
modified(void)
{
	return done != saved;
}

/* Changing the text, without keeping a record. */

static struct pos
raw_insert(struct pos at, const char *text, size_t len)
{
	size_t extra = 0, tail_len, row = at.row;
	struct line *l;
	char *tail;

	for (size_t i = 0; i < len; i++)
		extra += text[i] == '\n';
	if (!extra) {
		l = &lines[row];
		l->s = grow(l->s, &l->cap, l->n + len + 1, 1);
		memmove(l->s + at.col + len, l->s + at.col, l->n - at.col);
		if (len)
			memcpy(l->s + at.col, text, len);
		l->n += len;
		return (struct pos){ row, at.col + len };
	}
	lines = grow(lines, &lines_cap, nlines + extra, sizeof(*lines));
	memmove(lines + row + 1 + extra, lines + row + 1,
	    (nlines - row - 1) * sizeof(*lines));
	memset(lines + row + 1, 0, extra * sizeof(*lines));
	nlines += extra;

	/* What was after the position goes after the new text. */
	l = &lines[row];
	tail_len = l->n - at.col;
	if (!(tail = malloc(tail_len + 1)))
		err(1, NULL);
	if (tail_len)
		memcpy(tail, l->s + at.col, tail_len);
	l->n = at.col;
	for (;;) {
		const char *nl = len ? memchr(text, '\n', len) : NULL;
		size_t n = nl ? (size_t)(nl - text) : len;

		l = &lines[row];
		l->s = grow(l->s, &l->cap, l->n + n + tail_len + 1, 1);
		if (n)
			memcpy(l->s + l->n, text, n);
		l->n += n;
		if (!nl)
			break;
		text += n + 1;
		len -= n + 1;
		row++;
	}
	at = (struct pos){ row, l->n };
	memcpy(l->s + l->n, tail, tail_len);
	l->n += tail_len;
	free(tail);
	return at;
}

static char *
copy_text(struct pos a, struct pos b, size_t *len)
{
	size_t n = 0, at = 0;
	char *out;

	for (size_t r = a.row; r <= b.row; r++)
		n += lines[r].n + 1;
	if (!(out = malloc(n + 1)))
		err(1, NULL);
	for (size_t r = a.row; r <= b.row; r++) {
		size_t from = r == a.row ? a.col : 0;
		size_t to = r == b.row ? b.col : lines[r].n;

		if (to > from)
			memcpy(out + at, lines[r].s + from, to - from);
		at += to - from;
		if (r < b.row)
			out[at++] = '\n';
	}
	*len = at;
	return out;
}

static void
raw_delete(struct pos a, struct pos b)
{
	struct line *first = &lines[a.row], *last = &lines[b.row];
	size_t tail = last->n - b.col;

	if (a.row == b.row) {
		memmove(first->s + a.col, first->s + b.col, tail);
		first->n -= b.col - a.col;
		return;
	}
	first->s = grow(first->s, &first->cap, a.col + tail + 1, 1);
	if (tail)
		memcpy(first->s + a.col, last->s + b.col, tail);
	first->n = a.col + tail;
	for (size_t r = a.row + 1; r <= b.row; r++)
		free(lines[r].s);
	memmove(lines + a.row + 1, lines + b.row + 1,
	    (nlines - b.row - 1) * sizeof(*lines));
	nlines -= b.row - a.row;
}

/* Changing the text, with a record. */

static void
record(int inserted, struct pos a, struct pos b, char *text, size_t len)
{
	struct change *c;

	while (nchanges > done)
		free(changes[--nchanges].text);
	if (saved > done)
		saved = SIZE_MAX;	/* That version can't come back. */

	/* Typing adds to the last change, so it needn't be one per letter. */
	if (inserted && nchanges && done != saved) {
		c = &changes[nchanges - 1];
		if (c->inserted && c->group == group && c->b.row == a.row &&
		    c->b.col == a.col) {
			if (!(c->text = realloc(c->text, c->len + len + 1)))
				err(1, NULL);
			memcpy(c->text + c->len, text, len);
			c->len += len;
			c->b = b;
			free(text);
			return;
		}
	}
	changes = grow(changes, &changes_cap, nchanges + 1, sizeof(*changes));
	changes[nchanges++] = (struct change){ inserted, a, b, text, len, group,
	    cur };
	done = nchanges;
}

static struct pos
insert(struct pos at, const char *text, size_t len)
{
	struct pos end;
	char *copy;

	if (!len)
		return at;
	if (!(copy = malloc(len + 1)))
		err(1, NULL);
	memcpy(copy, text, len);
	end = raw_insert(at, text, len);
	record(1, at, end, copy, len);
	return end;
}

static void
delete(struct pos a, struct pos b)
{
	size_t len;
	char *text;

	if (!before(a, b))
		return;
	text = copy_text(a, b, &len);
	raw_delete(a, b);
	record(0, a, b, text, len);
}

static void
undo(void)
{
	unsigned g;

	if (!done) {
		snprintf(message, sizeof(message), "nothing to undo");
		return;
	}
	g = changes[done - 1].group;
	while (done && changes[done - 1].group == g) {
		struct change *c = &changes[--done];

		if (c->inserted)
			raw_delete(c->a, c->b);
		else
			(void)raw_insert(c->a, c->text, c->len);
		cur = c->cursor;
	}
}

static void
redo(void)
{
	unsigned g;

	if (done == nchanges) {
		snprintf(message, sizeof(message), "nothing to redo");
		return;
	}
	g = changes[done].group;
	while (done < nchanges && changes[done].group == g) {
		struct change *c = &changes[done++];

		if (c->inserted) {
			cur = raw_insert(c->a, c->text, c->len);
		} else {
			raw_delete(c->a, c->b);
			cur = c->a;
		}
	}
}

/* Characters and columns. */

/* How a character at column looks: its width on the screen. */
static int
shown_width(uint32_t c, int width, int column)
{
	if (c == '\t')
		return tab_width - column % tab_width;
	if (c == UTF8_BAD)
		return 4;		/* <9F> */
	if (c < ' ' || c == 0x7f)
		return 2;		/* ^A */
	return width;
}

/* The end of the character at col, with any accents that follow it. */
static size_t
char_end(const struct line *l, size_t col)
{
	uint32_t c;
	int w;
	size_t n;

	col += utf8_read(l->s + col, l->n - col, &c, &w);
	while (col < l->n) {
		n = utf8_read(l->s + col, l->n - col, &c, &w);
		if (w || c < ' ' || c == UTF8_BAD)
			break;
		col += n;
	}
	return col;
}

static size_t
char_start(const struct line *l, size_t col)
{
	size_t at = col > 64 ? col - 64 : 0, last;

	/* From somewhere safe before it, go forward. */
	while (at && ((unsigned char)l->s[at] & 0xc0) == 0x80)
		at--;
	for (last = at; at < col; at = char_end(l, at))
		last = at;
	return last;
}

static int
column_of(struct pos p)
{
	const struct line *l = &lines[p.row];
	int column = 0, w;
	uint32_t c;

	for (size_t i = 0; i < p.col && i < l->n;) {
		i += utf8_read(l->s + i, l->n - i, &c, &w);
		column += shown_width(c, w, column);
	}
	return column;
}

static size_t
col_at(size_t row, int target)
{
	const struct line *l = &lines[row];
	int column = 0, w;
	uint32_t c;
	size_t i = 0;

	while (i < l->n) {
		(void)utf8_read(l->s + i, l->n - i, &c, &w);
		w = shown_width(c, w, column);
		if (column + w > target)
			break;
		column += w;
		i = char_end(l, i);
	}
	return i;
}

static struct pos
one_left(struct pos p)
{
	if (p.col)
		p.col = char_start(&lines[p.row], p.col);
	else if (p.row)
		p.col = lines[--p.row].n;
	return p;
}

static struct pos
one_right(struct pos p)
{
	if (p.col < lines[p.row].n)
		p.col = char_end(&lines[p.row], p.col);
	else if (p.row + 1 < nlines) {
		p.row++;
		p.col = 0;
	}
	return p;
}

static int
in_word(struct pos p)
{
	unsigned char c;

	if (p.col >= lines[p.row].n)
		return 0;
	c = (unsigned char)lines[p.row].s[p.col];
	return isalnum(c) || c == '_' || c >= 0x80;
}

static struct pos
word_left(struct pos p)
{
	struct pos q = one_left(p);

	while ((q.row || q.col) && !in_word(q))
		q = one_left(q);
	while (q.col) {
		struct pos r = one_left(q);

		if (!in_word(r))
			break;
		q = r;
	}
	return q;
}

static struct pos
word_right(struct pos p)
{
	struct pos end = { nlines - 1, lines[nlines - 1].n };

	while (before(p, end) && !in_word(p))
		p = one_right(p);
	while (in_word(p))
		p = one_right(p);
	return p;
}

/* Files. */

/* Splits data into lines. The file "a\n" is the two lines "a" and "". */
static void
load(const char *data, size_t len)
{
	size_t crs = 0;

	lines = grow(lines, &lines_cap, 1, sizeof(*lines));
	memset(lines, 0, sizeof(*lines));
	nlines = 1;
	(void)raw_insert((struct pos){ 0, 0 }, data, len);

	/* Lines that end in CR LF all through are shown and kept as such. */
	for (size_t i = 0; i + 1 < nlines; i++)
		crs += lines[i].n && lines[i].s[lines[i].n - 1] == '\r';
	if (nlines > 1 && crs == nlines - 1) {
		crlf = 1;
		for (size_t i = 0; i + 1 < nlines; i++)
			lines[i].n--;
	}
}

static char *
read_all(int fd, size_t *len)
{
	size_t cap = 0;
	char *data = NULL;
	ssize_t n;

	*len = 0;
	do {
		data = grow(data, &cap, *len + 65536, 1);
		n = read(fd, data + *len, 65536);
		if (n > 0)
			*len += (size_t)n;
	} while (n > 0 || (n < 0 && errno == EINTR));
	if (n < 0) {
		int e = errno;

		free(data);
		errno = e;
		return NULL;
	}
	return data;
}

static void
open_path(void)
{
	size_t len;
	char *data;
	int fd = open(path, O_RDONLY | O_CLOEXEC);

	if (fd < 0) {
		if (errno != ENOENT)
			err(1, "%s", path);
		load("", 0);
		snprintf(message, sizeof(message), "a new file");
		return;
	}
	if (fstat(fd, &on_disk))
		err(1, "%s", path);
	if (!S_ISREG(on_disk.st_mode))
		errx(1, "%s: isn't a regular file", path);
	have_disk = 1;
	if (!(data = read_all(fd, &len)))
		err(1, "%s", path);
	close(fd);
	load(data, len);
	free(data);
	if (access(path, W_OK))
		snprintf(message, sizeof(message),
		    "you can't write to this file, only to a copy with ^O");
}

static int
write_lines(int fd)
{
	char *buf;
	size_t n = 0, size = 1 << 16;
	int ok = 1;

	if (!(buf = malloc(size)))
		return 0;
	for (size_t i = 0; ok && i < nlines; i++) {
		const char *part[2] = { lines[i].s, crlf ? "\r\n" : "\n" };
		size_t len[2] = { lines[i].n,
		    i + 1 == nlines ? 0 : crlf ? 2u : 1u };

		for (int k = 0; k < 2; k++)
			while (ok && len[k]) {
				size_t m = len[k] < size - n ? len[k] : size - n;

				memcpy(buf + n, part[k], m);
				part[k] += m;
				len[k] -= m;
				n += m;
				if (n == size) {
					ok = write(fd, buf, n) == (ssize_t)n;
					n = 0;
				}
			}
	}
	if (ok && n)
		ok = write(fd, buf, n) == (ssize_t)n;
	if (!ok && !errno)
		errno = ENOSPC;
	free(buf);
	return ok;
}

/* The name of a file next to path: ".name" and then suffix. */
static void
beside(char *out, size_t size, const char *suffix)
{
	const char *slash = path ? strrchr(path, '/') : NULL;
	int dir = slash ? (int)(slash - path) + 1 : 0;

	snprintf(out, size, "%.*s.%s%s", dir, path ? path : "",
	    slash ? slash + 1 : path ? path : "unnamed", suffix);
}

/*
 * Writes the text to path. The file itself is written, and not replaced by a new
 * one, so its owner, permissions and links stay. While that happens there is a
 * second copy next to it, in case the disk fills up or the machine stops.
 */
static int
save(void)
{
	char copy[PATH_MAX];
	struct stat now;
	int fd, copy_fd, ok;

	if (!path)
		return 0;
	if (!stat(path, &now)) {
		if (!S_ISREG(now.st_mode)) {
			snprintf(message, sizeof(message),
			    "%.300s isn't a regular file", path);
			return 0;
		}
	}
	beside(copy, sizeof(copy), ".bedit-copy");
	copy_fd = open(copy, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
	errno = 0;
	if (copy_fd >= 0 && (!write_lines(copy_fd) || fsync(copy_fd))) {
		snprintf(message, sizeof(message),
		    "not saved: %s. The file is as it was", strerror(errno));
		close(copy_fd);
		unlink(copy);
		return 0;
	}
	if (copy_fd >= 0)
		close(copy_fd);

	fd = open(path, O_WRONLY | O_CREAT | O_CLOEXEC, 0666);
	if (fd < 0) {
		snprintf(message, sizeof(message), "not saved: %s",
		    strerror(errno));
		if (copy_fd >= 0)
			unlink(copy);
		return 0;
	}
	errno = 0;
	ok = !ftruncate(fd, 0) && write_lines(fd) && !fsync(fd);
	if (!ok) {
		snprintf(message, sizeof(message), "NOT SAVED: %s%s%.300s",
		    strerror(errno), copy_fd >= 0 ? ". The text is in " : "",
		    copy_fd >= 0 ? copy : "");
		close(fd);
		return 0;
	}
	have_disk = !fstat(fd, &on_disk);
	close(fd);
	if (copy_fd >= 0)
		unlink(copy);
	saved = done;
	group++;
	snprintf(message, sizeof(message), "saved %.400s", path);
	return 1;
}

/* When there's no time to ask: leaves unsaved text in a file of its own. */
static void
rescue(void)
{
	const char *home = getenv("HOME");
	char name[PATH_MAX], suffix[32];
	int fd = -1;

	if (!modified())
		return;
	for (int i = 1; i < 100 && fd < 0; i++) {
		snprintf(suffix, sizeof(suffix), ".bedit-rescued%d", i);
		beside(name, sizeof(name), suffix);
		fd = open(name, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
		if (fd < 0 && errno != EEXIST && home) {
			snprintf(name, sizeof(name), "%s/unnamed%s", home,
			    suffix);
			fd = open(name, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC,
			    0600);
		}
	}
	if (fd >= 0 && write_lines(fd) && !fsync(fd))
		fprintf(stderr, "bedit: the unsaved text is in %s\n", name);
}

/* Drawing. */

static void
selection(struct pos *a, struct pos *b)
{
	*a = before(mark, cur) ? mark : cur;
	*b = before(mark, cur) ? cur : mark;
}

static int
gutter(void)
{
	int n = 1;

	if (!numbers)
		return 0;
	for (size_t i = nlines; i >= 10; i /= 10)
		n++;
	return (n < 4 ? 4 : n) + 1;
}

static int
text_rows(void)
{
	return term_rows > 5 ? term_rows - 2 : term_rows > 1 ? term_rows - 1 : 1;
}

static void
draw_line(size_t row, int room)
{
	const struct line *l = &lines[row];
	struct pos a = { 0, 0 }, b = { 0, 0 };
	int column = 0, w, looks = 0;	/* 1: selected, 2: not plain text. */
	uint32_t c;

	if (marking)
		selection(&a, &b);
	for (size_t i = 0; i < l->n && column < left + room;) {
		struct pos here = { row, i };
		size_t n = utf8_read(l->s + i, l->n - i, &c, &w);
		int width = shown_width(c, w, column);
		int now = marking && !before(here, a) && before(here, b);
		char text[16];

		if (c == UTF8_BAD || (c < ' ' && c != '\t') || c == 0x7f)
			now |= 2;
		if (now != looks) {
			term_puts(now & 1 ? "\033[0;7m" : now & 2 ?
			    "\033[0;1;31m" : "\033[m");
			looks = now;
		}
		if (c == UTF8_BAD)
			snprintf(text, sizeof(text), "<%02X>",
			    (unsigned char)l->s[i]);
		else if (c < ' ' || c == 0x7f)
			snprintf(text, sizeof(text), "^%c", (int)c ^ 0x40);
		if (c == '\t' || (now & 2) || column < left ||
		    column + width > left + room) {
			/* Cell by cell, as part of it may be off the screen. */
			for (int k = 0; k < width; k++)
				if (column + k >= left && column + k < left + room)
					term_put(now & 2 ? text + k : " ", 1);
		} else
			term_put(l->s + i, n);
		column += width;
		i += n;
	}
	/* Show that a line's end is selected too. */
	if (marking && column >= left && column < left + room &&
	    !before((struct pos){ row, l->n }, a) &&
	    before((struct pos){ row, l->n }, b))
		term_puts("\033[0;7m ");
	term_puts("\033[m\033[K");
}

static void
draw_bar(const char *text)
{
	int used = 0, w;
	uint32_t c;

	for (size_t n; *text; text += n) {
		n = utf8_read(text, strlen(text), &c, &w);
		if (used + w >= term_cols)
			break;
		if (c == UTF8_BAD || c < ' ' || c == 0x7f)
			term_puts("?");
		else
			term_put(text, n);
		used += w;
	}
}

static void
draw(void)
{
	int rows = text_rows(), side = gutter(), room = term_cols - side;
	int column = column_of(cur), half = term_cols / 3;
	const char *name = path ? path : "(no name)";
	int name_len = (int)strlen(name);
	char bar[1400];

	if (room < 2) {
		room = term_cols;
		side = 0;
	}
	/* Keep the cursor in view. */
	if (cur.row < top)
		top = cur.row;
	if (cur.row >= top + (size_t)rows)
		top = cur.row - (size_t)rows + 1;
	if (column < left)
		left = column > room / 4 ? column - room / 4 : 0;
	if (column >= left + room)
		left = column - room + room / 4 + 1;
	if (column < room - 1 && left && column < left + room / 8)
		left = 0;

	term_puts("\033[?25l");
	for (int i = 0; i < rows; i++) {
		size_t row = top + (size_t)i;

		term_printf("\033[%d;1H\033[m", i + 1);
		if (row >= nlines) {
			term_puts("\033[K");
			continue;
		}
		if (side)
			term_printf("\033[2m%*zu\033[m ", side - 1, row + 1);
		draw_line(row, room);
	}

	if (*message)
		snprintf(bar, sizeof(bar), " %s", message);
	else
		snprintf(bar, sizeof(bar), " %s%s%s  line %zu of %zu, column %d%s%s",
		    name_len > half ? "..." : "",
		    name + (name_len > half ? name_len - half : 0),
		    modified() ? " *" : "", cur.row + 1, nlines, column + 1,
		    crlf ? "  CRLF" : "", read_only ? "  read-only" : "");
	term_printf("\033[%d;1H\033[7m\033[K", rows + 1);
	draw_bar(bar);
	term_puts("\033[m");
	if (rows + 1 < term_rows) {
		term_printf("\033[%d;1H\033[K", rows + 2);
		draw_bar(" ^S Save  ^Q Quit  ^Z Undo  ^F Find  ^X Cut  ^C Copy  "
		    "^V Paste  F1 Help");
	}
	term_printf("\033[%d;%dH\033[?25h", (int)(cur.row - top) + 1,
	    side + column - left + 1);
}

/* Commands. */

/* Asks a question that has one-letter answers. Returns the letter, or 0. */
static int
choose(const char *question, const char *letters)
{
	for (;;) {
		int key;

		snprintf(message, sizeof(message), "%s", question);
		draw();
		key = term_key(-1, -1);
		*message = '\0';
		if (key == KEY_HANGUP || key == '\033' || key == CTRL_KEY('c') ||
		    key == CTRL_KEY('g'))
			return 0;
		if (key > 0 && key < 0x80 && strchr(letters, tolower(key)))
			return tolower(key);
	}
}

static int
may_change(void)
{
	if (read_only)
		snprintf(message, sizeof(message), "opened read-only");
	return !read_only;
}

static void
delete_selection(void)
{
	struct pos a, b;

	if (!marking)
		return;
	selection(&a, &b);
	delete(a, b);
	cur = a;
	marking = 0;
}

static void
type(const char *text, size_t len)
{
	if (!may_change())
		return;
	delete_selection();
	cur = insert(cur, text, len);
}

/* A selection, or else the whole line, goes on the clipboard. */
static void
copy(int cut)
{
	struct pos a = { cur.row, 0 }, b = { cur.row + 1, 0 };

	if (cut && !may_change())
		return;
	if (marking)
		selection(&a, &b);
	else if (cur.row + 1 == nlines)
		b = (struct pos){ cur.row, lines[cur.row].n };
	if (!before(a, b))
		return;
	free(clip);
	clip = copy_text(a, b, &clip_len);
	if (cut) {
		delete(a, b);
		cur = a;
	}
	marking = 0;
	if (!cut)
		snprintf(message, sizeof(message), "copied");
}

static void
new_line(void)
{
	const struct line *l = &lines[cur.row];
	size_t n = 0;
	char *text;

	if (!may_change())
		return;
	delete_selection();
	/* The new line starts as far in as this one. */
	l = &lines[cur.row];
	while (n < cur.col && (l->s[n] == ' ' || l->s[n] == '\t'))
		n++;
	if (!(text = malloc(n + 1)))
		err(1, NULL);
	*text = '\n';
	if (n)
		memcpy(text + 1, l->s, n);
	cur = insert(cur, text, n + 1);
	free(text);
}

/* Moves the selected lines, or this one, a tab in or out. */
static void
indent(int out)
{
	size_t first = cur.row, last = cur.row;

	if (!may_change())
		return;
	if (marking) {
		struct pos a, b;

		selection(&a, &b);
		first = a.row;
		last = b.col || b.row == a.row ? b.row : b.row - 1;
	}
	for (size_t r = first; r <= last; r++) {
		struct line *l = &lines[r];
		size_t n = 0;

		if (!out) {
			if (!l->n)
				continue;
			(void)insert((struct pos){ r, 0 }, "\t", 1);
			if (cur.row == r && cur.col)
				cur.col++;
			if (mark.row == r && mark.col)
				mark.col++;
			continue;
		}
		if (l->n && *l->s == '\t')
			n = 1;
		else
			while (n < l->n && n < (size_t)tab_width &&
			    l->s[n] == ' ')
				n++;
		delete((struct pos){ r, 0 }, (struct pos){ r, n });
		if (cur.row == r)
			cur.col -= cur.col < n ? cur.col : n;
		if (mark.row == r)
			mark.col -= mark.col < n ? mark.col : n;
	}
}

/* Looks for needle in l from col on. Capitals in it make case matter. */
static int
match_in(const struct line *l, size_t col, int up, size_t *found)
{
	size_t len = strlen(needle);
	int any = 0, exact = 0;

	for (const char *p = needle; *p; p++)
		exact |= isupper((unsigned char)*p) != 0;
	for (size_t i = up ? 0 : col; i + len <= l->n && (!up || i < col); i++) {
		size_t k = 0;

		while (k < len && (exact ? l->s[i + k] == needle[k] :
		    tolower((unsigned char)l->s[i + k]) ==
		    tolower((unsigned char)needle[k])))
			k++;
		if (k < len)
			continue;
		*found = i;
		any = 1;
		if (!up)
			break;
	}
	return any;
}

/* Finds needle after p, or before it, going round at the end. */
static int
find_from(struct pos p, int up, struct pos *found)
{
	size_t col;

	for (size_t i = 0; i <= nlines; i++) {
		size_t row = up ? (p.row + nlines - i % nlines) % nlines :
		    (p.row + i) % nlines;
		size_t from = i == 0 ? p.col : up ? SIZE_MAX : 0;

		if (match_in(&lines[row], from, up, &col)) {
			*found = (struct pos){ row, col };
			return 1;
		}
	}
	return 0;
}

static void
select_match(struct pos at)
{
	mark = at;
	cur = (struct pos){ at.row, at.col + strlen(needle) };
	marking = 1;
}

static void
find_next(int up)
{
	struct pos from = cur, at;

	if (!*needle)
		return;
	if (marking && up) {
		struct pos b;

		selection(&from, &b);
	}
	if (!find_from(from, up, &at)) {
		marking = 0;
		snprintf(message, sizeof(message), "not found: %.300s", needle);
		return;
	}
	if (up ? before(from, at) : before(at, from))
		snprintf(message, sizeof(message), "went round the end");
	select_match(at);
}

static void
replace(void)
{
	struct pos start = cur, at, last;
	int all = 0, wrapped = 0;
	size_t count = 0;

	if (!may_change() || !term_ask("Replace: ", needle, sizeof(needle)) ||
	    !*needle ||
	    !term_ask("With: ", replacement, sizeof(replacement)))
		return;
	marking = 0;
	last = start;
	while (find_from(cur, 0, &at)) {
		int answer = 'y';

		/* Stop after once round, wherever that began. */
		if (before(at, last)) {
			if (wrapped)
				break;
			wrapped = 1;
		}
		if (wrapped && !before(at, start))
			break;
		select_match(at);
		if (!all) {
			answer = choose("replace this one? y: yes  n: no  "
			    "a: all the rest  Esc: stop", "yna");
			if (!answer)
				break;
			all = answer == 'a';
		}
		marking = 0;
		if (answer != 'n') {
			struct pos end = cur;

			delete(at, end);
			cur = insert(at, replacement, strlen(replacement));
			/* The starting point moves with the text before it. */
			if (at.row == start.row && at.col < start.col)
				start.col = start.col + strlen(replacement) -
				    strlen(needle);
			count++;
		}
		last = cur;
		if (wrapped && !before(cur, start))
			break;
	}
	marking = 0;
	snprintf(message, sizeof(message), count == 1 ? "replaced %zu" :
	    count ? "replaced %zu" : "not found, or nothing replaced", count);
}

static void
go_to(void)
{
	char text[32] = "";
	unsigned long n;

	if (!term_ask("Go to line: ", text, sizeof(text)) || !*text)
		return;
	n = strtoul(text, NULL, 10);
	cur.row = n < 1 ? 0 : n > nlines ? nlines - 1 : n - 1;
	cur.col = 0;
	marking = 0;
}

static int
save_as(void)
{
	char name[PATH_MAX] = "", *old = path;
	struct stat st;

	if (path)
		strlcpy(name, path, sizeof(name));
	if (!term_ask("Save as: ", name, sizeof(name)) || !*name)
		return 0;
	if ((!old || strcmp(old, name)) && !stat(name, &st) &&
	    choose("that file exists. Replace it? y/n", "yn") != 'y')
		return 0;
	if (!(path = strdup(name)))
		err(1, NULL);
	if (!save()) {
		free(path);
		path = old;
		return 0;
	}
	free(old);
	read_only = 0;
	return 1;
}

static int
save_command(void)
{
	struct stat now;

	if (!path)
		return save_as();
	if (read_only)
		return may_change();
	/* Somebody else's changes shouldn't vanish without a word. */
	if (!stat(path, &now) ? !have_disk || now.st_size != on_disk.st_size ||
	    now.st_ino != on_disk.st_ino ||
	    now.st_mtim.tv_sec != on_disk.st_mtim.tv_sec ||
	    now.st_mtim.tv_nsec != on_disk.st_mtim.tv_nsec : 0) {
		if (choose("another program changed it. Save anyway? y/n",
		    "yn") != 'y')
			return 0;
	}
	return save();
}

/* Returns whether to leave. */
static int
quit(void)
{
	if (!modified())
		return 1;
	switch (choose("save the changes first? y: yes  n: no  Esc: go back",
	    "yn")) {
	case 'y': return save_command();
	case 'n': return 1;
	}
	return 0;
}

static void
paste_from_terminal(void)
{
	char *text = NULL;
	size_t n = 0, cap = 0;
	int key;

	while ((key = term_key(2000, -1)) != KEY_PASTE_END &&
	    key != KEY_HANGUP && key != KEY_NONE) {
		if (key >= 0x110000)
			continue;
		text = grow(text, &cap, n + 4, 1);
		if (key == '\r')
			key = '\n';
		n += utf8_write(text + n, (uint32_t)key);
	}
	if (n)
		type(text, n);
	free(text);
}

static void
help(void)
{
	static const char *const text[] = {
		"  ^S  save                 ^O  save under another name",
		"  ^Q  quit                 ^Z  undo      ^Y  redo",
		"",
		"  ^X  cut                  ^C  copy      ^V  paste",
		"      (the whole line, if nothing is selected)",
		"  ^A  select everything",
		"  Shift and a movement key selects. If your terminal can't do",
		"  that: ^Space starts a selection, and then just move.",
		"",
		"  ^F  find                 F3  the next one",
		"  ^R  find and replace     Shift-F3, or ^P  the previous one",
		"  ^L  go to a line         F2  line numbers",
		"",
		"  ^Left, ^Right  a word    ^Home, ^End  start, end of the text",
		"  Tab, Shift-Tab  move selected lines in, out",
		"  ^K  delete the line      ^W  delete the word before",
	};
	int rows = (int)(sizeof(text) / sizeof(*text));

	term_puts("\033[?25l\033[m\033[2J");
	for (int i = 0; i < rows && i < term_rows - 1; i++)
		term_printf("\033[%d;1H%s", i + 1, text[i]);
	term_printf("\033[%d;1H\033[7m press a key to go back \033[m",
	    term_rows);
	(void)term_key(-1, -1);
	term_puts("\033[2J");
}

/* Moves the cursor if key is a movement. Returns whether it was. */
static int
move(int key)
{
	int plain = key & ~(KEY_SHIFT | KEY_CTRL | KEY_ALT);
	int by_word = (key & (KEY_CTRL | KEY_ALT)) != 0, vertical = 0;
	size_t page = text_rows() > 1 ? (size_t)text_rows() - 1 : 1, step = 1;
	struct pos to = cur;

	/* Alt with an ordinary letter isn't one of these. */
	if (plain < KEY_UP || plain > KEY_PAGE_DOWN)
		return 0;
	switch (plain) {
	case KEY_LEFT:
		to = by_word ? word_left(cur) : one_left(cur);
		break;
	case KEY_RIGHT:
		to = by_word ? word_right(cur) : one_right(cur);
		break;
	case KEY_HOME:
		if (by_word)
			to = (struct pos){ 0, 0 };
		else {
			/* To the start of the text, or else of the line. */
			const struct line *l = &lines[cur.row];
			size_t n = 0;

			while (n < l->n && (l->s[n] == ' ' || l->s[n] == '\t'))
				n++;
			to.col = cur.col == n ? 0 : n;
		}
		break;
	case KEY_END:
		if (by_word)
			to.row = nlines - 1;
		to.col = lines[to.row].n;
		break;
	case KEY_PAGE_UP:
		step = page;
		/* FALLTHROUGH */
	case KEY_UP:
		vertical = 1;
		if (want < 0)
			want = column_of(cur);
		to.row = cur.row > step ? cur.row - step : 0;
		to.col = cur.row ? col_at(to.row, want) : 0;
		break;
	case KEY_PAGE_DOWN:
		step = page;
		/* FALLTHROUGH */
	case KEY_DOWN:
		vertical = 1;
		if (want < 0)
			want = column_of(cur);
		to.row = cur.row + step < nlines ? cur.row + step : nlines - 1;
		to.col = cur.row + 1 < nlines ? col_at(to.row, want) :
		    lines[to.row].n;
		break;
	}
	if ((key & KEY_SHIFT) && !marking) {
		mark = cur;
		marking = 1;
	}
	cur = to;
	if (!vertical)
		want = -1;
	return 1;
}

static int
run(void)
{
	int typing = 0;		/* The last key was an ordinary letter. */
	int sticky = 0;		/* ^Space was used, so moving selects. */

	for (;;) {
		int key, was_typing = typing;
		char text[8];
		struct pos a;

		if (marking && mark.row == cur.row && mark.col == cur.col &&
		    !sticky)
			marking = 0;
		draw();
		key = term_key(-1, -1);
		if (key == KEY_NONE)
			continue;
		if (key == KEY_RESIZE) {
			term_puts("\033[2J");
			continue;
		}
		if (key == KEY_HANGUP) {
			term_close();
			rescue();
			return 1;
		}
		*message = '\0';

		if (move(key)) {
			typing = 0;
			if (!(key & KEY_SHIFT) && !sticky)
				marking = 0;
			continue;
		}
		want = -1;
		typing = (key >= ' ' && key < 0x110000 && key != 0x7f);
		/* A space starts a new step for undo, and so does all else. */
		if (!typing || !was_typing || key == ' ' || marking)
			group++;
		if (key != CTRL_KEY(' ') && key != KEY_F1 + 1)
			sticky = 0;

		switch (key) {
		case CTRL_KEY('q'):
			if (quit())
				return 0;
			break;
		case CTRL_KEY('s'):
			(void)save_command();
			break;
		case CTRL_KEY('o'):
			(void)save_as();
			break;
		case CTRL_KEY('z'):
		case CTRL_KEY('y'):
			if (may_change())
				key == CTRL_KEY('z') ? undo() : redo();
			marking = 0;
			break;
		case CTRL_KEY('x'):
		case CTRL_KEY('c'):
			copy(key == CTRL_KEY('x'));
			break;
		case CTRL_KEY('v'):
			if (clip_len)
				type(clip, clip_len);
			break;
		case CTRL_KEY('a'):
			mark = (struct pos){ 0, 0 };
			cur = (struct pos){ nlines - 1, lines[nlines - 1].n };
			marking = 1;
			break;
		case CTRL_KEY(' '):
			sticky = marking = !sticky;
			mark = cur;
			break;
		case CTRL_KEY('f'):
			if (term_ask("Find: ", needle, sizeof(needle)))
				find_next(0);
			break;
		case CTRL_KEY('n'):
		case KEY_F1 + 2:
			find_next(0);
			break;
		case CTRL_KEY('p'):
		case (KEY_F1 + 2) | KEY_SHIFT:
			find_next(1);
			break;
		case CTRL_KEY('r'):
			replace();
			break;
		case CTRL_KEY('l'):
		case CTRL_KEY('g'):
			go_to();
			break;
		case CTRL_KEY('k'):
			if (!may_change())
				break;
			marking = 0;
			a = (struct pos){ cur.row, 0 };
			if (cur.row + 1 < nlines)
				delete(a, (struct pos){ cur.row + 1, 0 });
			else
				delete(a, (struct pos){ cur.row,
				    lines[cur.row].n });
			cur = a;
			break;
		case CTRL_KEY('w'):
		case CTRL_KEY('h') | KEY_ALT:
		case 0x7f | KEY_ALT:
		case CTRL_KEY('h'):
		case 0x7f:
			if (!may_change())
				break;
			if (marking) {
				delete_selection();
				break;
			}
			a = key == 0x7f || key == CTRL_KEY('h') ?
			    one_left(cur) : word_left(cur);
			delete(a, cur);
			cur = a;
			break;
		case KEY_DELETE:
		case CTRL_KEY('d'):
		case KEY_DELETE | KEY_CTRL:
			if (!may_change())
				break;
			if (marking)
				delete_selection();
			else
				delete(cur, key & KEY_CTRL ? word_right(cur) :
				    one_right(cur));
			break;
		case '\r':
		case '\n':
			new_line();
			break;
		case '\t':
			if (marking && mark.row != cur.row)
				indent(0);
			else
				type("\t", 1);
			break;
		case KEY_BACKTAB:
			indent(1);
			break;
		case KEY_PASTE:
			paste_from_terminal();
			break;
		case KEY_F1:
			help();
			break;
		case KEY_F1 + 1:
			numbers = !numbers;
			break;
		case '\033':
			marking = 0;
			break;
		default:
			if (typing)
				type(text, utf8_write(text, (uint32_t)key));
			else
				snprintf(message, sizeof(message),
				    "that key does nothing here; F1 is help");
		}
	}
}

static _Noreturn void
usage(void)
{
	fprintf(stderr, "usage: bedit [-nr] [-t width] [+line] [file | -]\n");
	exit(1);
}

int
main(int argc, char **argv)
{
	unsigned long start = 1;
	const char *problem;
	int ch;

	/* Programs and people start vi when they want an editor. */
	if (!strcmp(getprogname(), "view"))
		read_only = 1;
	for (;;) {
		while (argc > 1 && argv[1][0] == '+') {
			start = strtoul(argv[1] + 1, NULL, 10);
			argv++;
			argc--;
		}
		if ((ch = getopt(argc, argv, "+nrRt:")) == -1)
			break;
		switch (ch) {
		case 'n': numbers = 1; break;
		case 'r':
		case 'R': read_only = 1; break;
		case 't':
			tab_width = (int)strtonum(optarg, 1, 32, &problem);
			if (problem)
				errx(1, "%s: %s", optarg, problem);
			break;
		default: usage();
		}
	}
	argv += optind;
	argc -= optind;
	if (argc && **argv == '+') {
		start = strtoul(*argv++ + 1, NULL, 10);
		argc--;
	}
	if (argc > 1)
		usage();
	if (!isatty(STDOUT_FILENO))
		errx(1, "the output has to be a terminal");

	if (argc && !strcmp(*argv, "-")) {
		size_t len;
		char *data = read_all(STDIN_FILENO, &len);

		if (!data)
			err(1, "standard input");
		load(data, len);
		free(data);
	} else if (argc) {
		if (!(path = strdup(*argv)))
			err(1, NULL);
		open_path();
	} else
		load("", 0);
	cur.row = start < 1 ? 0 : start > nlines ? nlines - 1 : start - 1;
	top = cur.row > 5 ? cur.row - 5 : 0;

	if (!*message && (!strcmp(getprogname(), "vi") || read_only))
		snprintf(message, sizeof(message), read_only ? "only to look at. ^Q "
		    "quits" : "this is bedit: ^S saves, ^Q quits, F1 is help");
	term_open(1);
	return run();
}
