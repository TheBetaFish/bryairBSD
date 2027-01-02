/* SPDX-License-Identifier: 0BSD */
/*
 * Lays a page out in lines of characters that are all as wide. Bold ones are printed over
 * themselves, and the others that stand out over a line, as on paper: pagers know what's meant.
 */
#include <err.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "man.h"

#define TAB	5
#define HARD	0xa0		/* a blank that keeps words together */

static void
put_cell(struct out *o, const struct cell *c)
{
	uint32_t cp = c->cp == HARD && !o->utf8 ? ' ' : c->cp;

	if (!c->cp)
		return;
	if (cp == ' ') {
		addc(&o->buf, ' ');
		return;
	}
	if (c->ascii) {
		/* One over another */
		for (int i = 0; i < 3; i += 2) {
			struct cell half = { .cp = (unsigned char)c->ascii[i], .font = c->font };

			if (i)
				addc(&o->buf, '\b');
			put_cell(o, &half);
		}
		return;
	}
	if (c->font & ITALIC)
		adds(&o->buf, "_\b");
	if (c->font & BOLD) {
		add_rune(&o->buf, cp);
		addc(&o->buf, '\b');
	}
	add_rune(&o->buf, cp);
}

static void
room(struct cell **list, size_t *has, size_t n)
{
	if (n <= *has)
		return;
	*has = n * 2 + 128;
	if (!(*list = realloc(*list, *has * sizeof(**list))))
		err(6, NULL);
}

static void
flush(struct out *o)
{
	size_t n = o->line_n, shift = 0;
	int over;

	while (n > o->from && (o->line[n - 1].cp == ' ' || (o->line[n - 1].cp == HARD && !o->utf8)))
		n--;
	if (o->caught) {
		struct cell **line = realloc(*o->caught, sizeof(*line) * ((size_t)o->catches + 1));
		size_t *ns = realloc(*o->caught_n, sizeof(*ns) * ((size_t)o->catches + 1));

		if (!line || !ns)
			err(6, NULL);
		*o->caught = line;
		*o->caught_n = ns;
		line[o->catches] = grab(n + 1, sizeof(**line));
		memcpy(line[o->catches], o->line, n * sizeof(**line));
		ns[o->catches++] = n;
		o->line_n = o->from = 0;
		o->tocol = -1;
		return;
	}
	over = o->right - (int)n;
	if (over > 0 && o->centred)
		shift = (size_t)over / 2;
	else if (over > 0 && o->to_right)
		shift = (size_t)over;
	if (n > o->from)
		for (; shift; shift--)
			addc(&o->buf, ' ');
	for (size_t i = 0; i < n; i++)
		put_cell(o, &o->line[i]);
	addc(&o->buf, '\n');
	o->lines++;
	o->line_n = o->from = 0;
	o->tocol = -1;
}

static void commit(struct out *);

/* Words that are kept together but longer than a line are broken after all. */
static bool
split(struct out *o, int start)
{
	size_t all = o->word_n, at = 0, rest;
	struct cell *word = o->word;

	if (o->line_n && o->keep && (int)o->line_n > o->left)
		flush(o);
	if (!o->line_n)
		start = o->tocol >= 0 ? o->tocol : o->once >= 0 ? o->once : o->left;
	for (size_t i = 1; i + 1 < all; i++)
		if (word[i].cp == ' ' && (!at || start + (int)i <= o->right))
			at = i;
	if (!at)
		return false;
	rest = all - at - 1;
	o->word_n = at;
	commit(o);
	memmove(word, word + at + 1, rest * sizeof(*word));
	o->word_n = rest;
	o->gap = 1;
	commit(o);
	return true;
}

/* Puts the word that's been collected on the line, or the next one. */
static void
commit(struct out *o)
{
	static const struct cell blank = { .cp = ' ' };
	size_t at;
	int start;

	if (!o->word_n)
		return;
	start = (o->tocol >= 0 ? o->tocol : (int)o->line_n) + o->gap;
	if (!o->as_is && (int)o->word_n > o->right - o->left && split(o, start))
		return;
	if (o->line_n && !o->as_is && start + (int)o->word_n > o->right &&
	    start > (o->once >= 0 ? o->once : o->left)) {
		flush(o);
		o->gap = 0;
	}
	if (!o->line_n) {
		start = o->tocol >= 0 ? o->tocol : o->once >= 0 ? o->once : o->left;
		start += o->gap;
		if (start < 0)
			start = 0;
		o->from = (size_t)start;
	}
	o->once = o->tocol = -1;
	at = (size_t)start;
	room(&o->line, &o->line_room, at + o->word_n);
	while (o->line_n < at)
		o->line[o->line_n++] = blank;
	memcpy(o->line + at, o->word, o->word_n * sizeof(*o->word));
	if (at + o->word_n > o->line_n)
		o->line_n = at + o->word_n;
	o->word_n = 0;
	o->gap = 0;
	if (o->ends) {
		o->ends = false;
		flush(o);
	}
}

static void
newline(struct out *o)
{
	commit(o);
	if (o->line_n)
		flush(o);
	o->gap = 0;
	o->tocol = o->once = -1;
	o->glue = true;
	o->sentence = false;
}

static bool
line(struct out *o)
{
	bool any = o->word_n || o->line_n;

	newline(o);
	return any;
}

static void
space(struct out *o, int n)
{
	newline(o);
	while (n-- > 0) {
		addc(&o->buf, '\n');
		o->lines++;
	}
}

static int
now_at(struct out *o)
{
	return o->tocol >= 0 ? o->tocol + o->gap : o->line_n ? (int)o->line_n + o->gap :
	    (o->once >= 0 ? o->once : o->left) + (o->as_is ? o->gap : 0);
}

static void
tabulate(struct out *o)
{
	int base, at, next, i, last = 0;

	commit(o);
	at = now_at(o);
	base = o->left;
	at -= base;
	next = -1;
	for (i = 0; i < o->tabs_n && next < 0; i++) {
		last = o->tabs[i];
		if (last > at)
			next = last;
	}
	if (next < 0 && o->tabs_n && o->tabs_again > 0)
		for (next = last; next <= at; next += o->tabs_again)
			;
	else if (next < 0 && !o->tabs_n)
		next = (at < 0 ? 0 : at / o->tab + 1) * o->tab;
	if (next < 0)
		return;
	o->tocol = base + next;
	o->gap = 0;
}

static void
character(struct out *o, uint32_t cp, const char *ascii)
{
	struct cell c = { .cp = cp, .font = (uint8_t)o->font };
	int wide = 1;

	if (o->hidden)
		return;
	if (o->above && o->word_n)
		o->word_n--;
	o->above = false;
	if (cp >= 0x80 && cp != HARD && !o->utf8) {
		if (!ascii)
			ascii = in_ascii(cp);
		if (ascii[0] && ascii[1] == '\b') {
			c.ascii = ascii;
			room(&o->word, &o->word_room, o->word_n + 1);
			o->word[o->word_n++] = c;
			return;
		}
		for (; *ascii; ascii++) {
			c.cp = (unsigned char)*ascii;
			room(&o->word, &o->word_room, o->word_n + 1);
			o->word[o->word_n++] = c;
		}
		return;
	}
	if (cp >= 0x300 && (wide = wcwidth((wchar_t)cp)) < 0)
		wide = 1;
	room(&o->word, &o->word_room, o->word_n + 2);
	o->word[o->word_n++] = c;
	if (wide == 2) {
		c.cp = 0;
		o->word[o->word_n++] = c;
	}
}

/* Words with one blank before the first, unless they're to be glued to what's there. */
static void
words(struct out *o, const char *s)
{
	const char *before = s, *instead, *start = s;
	struct esc e;
	uint32_t cp;
	size_t n;

	o->fresh = false;
	if (o->keep_soon) {
		o->keep_soon = false;
		if (!o->glue) {
			commit(o);
			o->gap += 1 + o->sentence;
		}
		o->glue = o->keep = true;
	}
	if (!o->glue) {
		if (o->keep && (o->word_n || o->line_n)) {
			if (!o->word_n && o->tocol >= 0)
				;
			else if (o->word_n)
				character(o, ' ', NULL);
			else
				o->gap++;
		} else {
			commit(o);
			o->gap++;
		}
	}
	if (o->sentence && !o->glue && !o->keep)
		o->gap++;
	o->glue = o->sentence = false;
	while (*s) {
		n = 1;
		if (*s == '\\')
			n = (size_t)(esc_read(s + 1, &e) - s);
		else if (*s & 0x80)
			n = rune(s, &cp);
		if ((instead = roff_instead(o->roff, s, n))) {
			struct roff *r = o->roff;

			o->roff = NULL;
			o->glue = true;
			words(o, instead);
			o->roff = r;
			s += n;
			continue;
		}
		if (*s == ' ') {
			if (o->keep && o->word_n) {
				character(o, ' ', NULL);
			} else {
				commit(o);
				o->gap++;
			}
			s++;
			continue;
		}
		if (*s == '\t') {
			tabulate(o);
			s++;
			continue;
		}
		if (*s != '\\') {
			n = rune(s, &cp);
			if (cp >= 0x80 && cp < 0xa0)
				cp = '?';
			if (cp >= ' ')
				character(o, cp, NULL);
			if (*s == '-' && s > start && letter_of(*before) && letter_of(s[1]) && !o->keep &&
			    o->hyphens) {
				commit(o);
				o->gap = 0;
			}
			before = s;
			s += n;
			continue;
		}
		before = s;
		s += n;
		switch (e.kind) {
		case E_CHAR:
			if (e.cp == '\t')
				tabulate(o);
			else
				character(o, e.cp, e.ascii);
			break;
		case E_BLANK:
			character(o, HARD, NULL);
			break;
		case E_FONT:
			out_font(o, e.n);
			break;
		case E_GLUE:
			if (!*s)
				o->glue = true;
			break;
		case E_MOVE:
			if (e.from_left) {
				commit(o);
				o->tocol = o->left + e.n;
			} else if (e.n < 0) {
				o->word_n -= o->word_n < (size_t)-e.n ? o->word_n : (size_t)-e.n;
			} else {
				while (e.n--)
					character(o, ' ', NULL);
			}
			break;
		case E_LINE:
			while (e.n-- > 0)
				character(o, e.cp, e.ascii);
			break;
		case E_ABOVE:
			n = *s == '\\' ? (size_t)(esc_read(s + 1, &e) - s) : rune(s, &cp);
			if (*s && s[n] && s[n] != ' ')
				s += n;		/* the next one covers it */
			break;
		case E_LAST: {
			const char *a = e.arg, *last = a;
			struct esc in;

			while (a < e.arg + e.len) {
				last = a;
				a += *a == '\\' ? (size_t)(esc_read(a + 1, &in) - a) :
				    rune(a, &cp);
			}
			if (e.len && *last == '\\' && in.kind == E_CHAR)
				character(o, in.cp, in.ascii);
			else if (e.len && *last != '\\')
				character(o, cp, NULL);
			break;
		}
		case E_END:
			o->ends = true;
			break;
		case E_LEFT_OUT:
			o->hidden = e.n;
			break;
		default:
			break;
		}
	}
}

static void
heading(struct out *o, int level, bool begins)
{
	if (begins) {
		/* A section can begin with a part of it. */
		newline(o);
		if (!o->fresh)
			space(o, 1);
		o->left = level == 1 ? 0 : o->indent > 2 ? 3 : o->indent;
		out_font(o, BOLD);
		o->font_before = BOLD;
		return;
	}
	newline(o);
	o->font = o->font_before = ROMAN;
	o->left = o->indent;
	o->fresh = true;
}

static void
block(struct out *o, int kind, int n, bool begins)
{
	if (begins && kind == BLOCK_NAME && o->once < 0 && !o->line_n)
		o->once = o->left;
	if (!begins)
		commit(o);
	o->left += n;
}

/* A row of a table ends with a line, even if that's empty by now. */
static void
end_row(struct out *o, struct list *l)
{
	if (l->kind == LIST_COLUMN && l->items && !o->line_n && !o->word_n)
		space(o, 1);
}

static void
list(struct out *o, struct list *l, int what)
{
	char number[16];
	int body = l->left + l->width;

	switch (what) {
	case AT_START:
		newline(o);
		o->left += l->offset;
		l->left = o->left;
		break;
	case AT_ITEM:
		end_row(o, l);
		newline(o);
		l->items++;
		l->cell = 0;
		o->left = l->left;
		if (l->kind == LIST_TAG || l->kind == LIST_HANG || l->kind == LIST_MARK ||
		    l->kind == LIST_NUMBER) {
			o->once = l->left;
			if (l->least > 1 || l->kind == LIST_MARK || l->kind == LIST_NUMBER)
				o->left = body;
		}
		o->glue = true;
		if (l->kind == LIST_MARK || l->kind == LIST_NUMBER) {
			int font = o->font;

			snprintf(number, sizeof(number), "%d.", l->items);
			if (l->kind == LIST_MARK && l->mark[0] == '\\')
				o->font = BOLD;
			words(o, l->kind == LIST_MARK ? l->mark : number);
			o->font = font;
			commit(o);
		}
		break;
	case AT_BODY:
		if (l->kind == LIST_INSET || l->kind == LIST_DIAG || l->kind == LIST_ITEM)
			break;
		commit(o);
		o->sentence = false;
		if (l->kind == LIST_OHANG) {
			newline(o);
			break;
		}
		o->left = body;
		if (!o->line_n) {
			o->gap = 0;
			o->glue = true;
			if (l->kind != LIST_HANG || o->once < 0)
				o->once = -1;
			else
				o->once = body;
			break;
		}
		if ((int)o->line_n + l->least <= body) {
			o->tocol = body;
			o->gap = 0;
			o->glue = true;
		} else if (l->kind == LIST_HANG || l->kind == LIST_MARK || l->kind == LIST_NUMBER) {
			o->glue = false;
		} else {
			newline(o);
		}
		break;
	case AT_CELL: {
		int at = l->left, i;

		commit(o);
		for (i = 0; i < l->cell && i < l->columns; i++)
			at += l->widths[i];
		if (l->cell > l->columns) {
			at = (int)o->line_n;
		} else if (l->cell && o->line_n && (int)o->line_n + l->least > at) {
			newline(o);
		}
		o->left = at;
		o->right = o->width;
		if (l->cell < l->columns && at + l->widths[l->cell] > o->right)
			o->right = at + l->widths[l->cell];
		if (l->cell && o->line_n)
			o->tocol = at;
		else
			o->tocol = at, o->once = -1;
		o->gap = 0;
		o->glue = true;
		l->cell++;
		break;
	}
	case AT_END:
		end_row(o, l);
		newline(o);
		o->right = o->width;
		o->left = l->left - l->offset;
		break;
	}
}

/* Left, middle, and right of a line */
static void
three(struct out *o, const char *a, const char *b, const char *c, bool top)
{
	const char *const s[] = { a, b, c };
	bool narrow = top && columns(a) + columns(b) + columns(c) + 3 > o->right;
	bool as_is = o->as_is;

	newline(o);
	o->font = ROMAN;
	o->left = 0;
	o->as_is = true;
	for (int i = 0; i < 3; i++) {
		int n = columns(s[i]), at = i == 1 ? (o->right - n + 1) / 2 : i ? o->right - n : 0;

		if (i == 1 && narrow)
			at = o->right - n;
		if (i && at <= (int)o->line_n) {
			if (i == 2 && narrow)
				break;
			flush(o);
		}
		o->glue = true;
		o->tocol = at;
		if (*s[i])
			words(o, s[i]);
		commit(o);
	}
	newline(o);
	o->as_is = as_is;
}

static void
start(struct out *o, const char *title, const char *volume)
{
	o->right = o->width;
	o->tab = TAB;
	o->once = o->tocol = -1;
	three(o, title, volume, title, true);
	o->left = o->indent;
	o->fresh = false;
}

static void
finish(struct out *o, const char *left, const char *middle, const char *right)
{
	newline(o);
	o->centred = o->to_right = false;
	o->right = o->width;
	space(o, 1);
	three(o, left, middle, right, false);
	free(o->line);
	free(o->word);
}

static void
span(struct out *o, const char *what, const char *to)
{
	(void)o;
	(void)what;
	(void)to;
}

/*
 * Tables. Every cell is laid out by itself first, in lines that are caught rather than written,
 * and then put together.
 */
struct laid {
	struct cell **line;
	size_t *n;
	int lines;
	int before;		/* columns up to the point of a number */
};

static void
free_laid(struct laid *l)
{
	for (int i = 0; i < l->lines; i++)
		free(l->line[i]);
	free(l->line);
	free(l->n);
}

static void
lay_out(struct out *o, struct tcell *c, int width, struct laid *l)
{
	struct out in = { .to = o->to, .roff = o->roff, .utf8 = o->utf8, .right = width,
	    .once = -1, .tocol = -1, .tab = o->tab, .glue = true, .as_is = !c->block,
	    .hyphens = true };

	memset(l, 0, sizeof(*l));
	if (!c->text)
		return;
	in.font = in.font_before = c->font;
	in.caught = &l->line;
	in.caught_n = &l->n;
	words(&in, c->text);
	newline(&in);
	l->lines = in.catches;
	free(in.line);
	free(in.word);
	free(in.buf.s);
}

static int
longest_word(const char *s)
{
	int most = 0;

	while (*s) {
		size_t n = strcspn(s, " ");
		char *word;
		int w;

		while (n && s[n] && s[n - 1] == '\\')
			n += 1 + strcspn(s + n + 1, " ");
		word = copy(s, n);
		w = columns(word);
		free(word);
		if (w > most)
			most = w;
		s += n;
		s += strspn(s, " ");
	}
	return most;
}

/* Where the point of a number is, or its end */
static int
point(const struct table *t, const char *s)
{
	const char *at = strrchr(s, t->point);
	char *front;
	int n;

	if (!at || ((at[1] < '0' || at[1] > '9') && (at == s || at[-1] < '0' || at[-1] > '9'))) {
		for (at = s + strlen(s); at > s && (at[-1] < '0' || at[-1] > '9'); at--)
			;
	}
	front = copy(s, (size_t)(at - s));
	n = columns(front);
	free(front);
	return n;
}

static bool
has_digit(const char *s)
{
	return strpbrk(s, "0123456789") != NULL;
}

static int
span_end(const struct table *t, const struct trow *row, int c)
{
	while (c + 1 < t->columns && row->cell[c + 1].kind == CELL_ACROSS)
		c++;
	return c;
}

/* How wide the columns are */
static void
widths(struct out *o, struct table *t, int *before, int *after, int edges)
{
	int given[t->columns];
	int all = o->width, each = all / (t->columns + 1), total, rest = 0, most = 0, left;

	memcpy(given, t->width, sizeof(given));
	for (int c = 0; c < t->columns; c++) {
		if (t->gap[c] < 0)
			t->gap[c] = 3;
		if (!t->width[c])
			t->width[c] = 1;
	}
	/* Blocks of text take a share of the line, unless their column is wider. */
	for (int i = 0; i < t->rows; i++)
		for (int c = 0; c < t->columns; c++) {
			struct tcell *k = &t->row[i].cell[c];

			if (!k->text || k->ignore || span_end(t, &t->row[i], c) > c)
				continue;
			if (k->kind == CELL_NUMBER && !k->block && has_digit(k->text)) {
				int n = columns(k->text), p = point(t, k->text);

				if (p > before[c])
					before[c] = p;
				if (n - p > after[c])
					after[c] = n - p;
			}
		}
	for (int i = 0; i < t->rows; i++)
		for (int c = 0; c < t->columns; c++) {
			struct tcell *k = &t->row[i].cell[c];
			int n = 0;

			if (!k->text || k->ignore || span_end(t, &t->row[i], c) > c)
				continue;
			if (k->block) {
				struct laid l;
				int within = given[c] ? given[c] : each;

				if (t->rest[c])
					continue;
				lay_out(o, k, within, &l);
				for (int j = 0; j < l.lines; j++)
					if ((int)l.n[j] > n)
						n = (int)l.n[j];
				free_laid(&l);
			} else if (k->kind == CELL_NUMBER && has_digit(k->text)) {
				n = before[c] + after[c];
			} else {
				n = columns(k->text);
			}
			if (n > 1000)
				n = 1000;
			if (n > t->width[c])
				t->width[c] = n;
		}
	/* Cells across several columns widen the smallest of them. */
	for (int i = 0; i < t->rows; i++)
		for (int c = 0; c < t->columns; c++) {
			struct tcell *k = &t->row[i].cell[c];
			int end = span_end(t, &t->row[i], c), need, was[t->columns];

			if (!k->text || k->ignore || end == c)
				continue;
			need = k->block ? longest_word(k->text) : columns(k->text);
			if (need > 1000)
				need = 1000;
			for (int j = c; j <= end; j++) {
				need -= t->width[j] + (j < end ? t->gap[j] : 0);
				was[j] = t->width[j];
			}
			while (need-- > 0) {
				int least = c;

				for (int j = c; j <= end; j++)
					if (t->width[j] < t->width[least] ||
					    (t->width[j] == t->width[least] &&
					    was[j] < was[least]))
						least = j;
				t->width[least]++;
			}
			c = end;
		}
	for (int c = 0; c < t->columns; c++)
		if (t->same[c] && t->width[c] > most)
			most = t->width[c];
	for (int c = 0; c < t->columns; c++)
		if (t->same[c])
			t->width[c] = most;
	total = edges;
	for (int c = 0; c < t->columns; c++) {
		if (t->rest[c])
			rest++;
		else
			total += t->width[c];
		if (c < t->columns - 1)
			total += t->gap[c];
	}
	left = o->right - o->left - total;
	for (int c = 0; c < t->columns; c++)
		if (t->rest[c]) {
			int share = (left + rest - 1) / rest;

			if (share > t->width[c])
				t->width[c] = share;
			left -= t->width[c];
			rest--;
		}
}

#define NONE	(-2)		/* no row at all, beyond the frame */

/* A piece of a line with what joins it: 1 is a thin and 2 a thick line. */
static void
joint(struct out *o, int at, int l, int r, int u, int d, bool between)
{
	/* By left, right, up, down */
	static const uint16_t all[3][3][3][3] = {
		{ { { ' ', 0x2577, 0x257b }, { 0x2575, 0x2502, 0x257d }, { 0x2579, 0x257f, 0x2503 } },
		  { { 0x2576, 0x250c, 0x250e }, { 0x2514, 0x251c, 0x251f }, { 0x2516, 0x251e, 0x2520 } },
		  { { 0x257a, 0x250d, 0x250f }, { 0x2515, 0x251d, 0x2522 }, { 0x2517, 0x2521, 0x2523 } } },
		{ { { 0x2574, 0x2510, 0x2512 }, { 0x2518, 0x2524, 0x2527 }, { 0x251a, 0x2526, 0x2528 } },
		  { { 0x2500, 0x252c, 0x2530 }, { 0x2534, 0x253c, 0x2541 }, { 0x2538, 0x2540, 0x2542 } },
		  { { 0x257c, 0x252e, 0x2532 }, { 0x2536, 0x253e, 0x2546 }, { 0x253a, 0x2544, 0x254a } } },
		{ { { 0x2578, 0x2511, 0x2513 }, { 0x2519, 0x2525, 0x252a }, { 0x251b, 0x2529, 0x252b } },
		  { { 0x257e, 0x252d, 0x2531 }, { 0x2535, 0x253d, 0x2545 }, { 0x2539, 0x2543, 0x2549 } },
		  { { 0x2501, 0x252f, 0x2533 }, { 0x2537, 0x253f, 0x2548 }, { 0x253b, 0x2547, 0x254b } } },
	};
	struct cell c = { .cp = all[l][r][u][d] };

	if (at < 0 || (size_t)at >= o->line_room)
		return;
	/* Two bars are two characters there. */
	if (!o->utf8 && (u == 2 || d == 2) && between) {
		joint(o, at, l, r, u > 0, d > 0, false);
		joint(o, at + 1, l, r, u > 0, d > 0, false);
		return;
	}
	if (!o->utf8)
		c.cp = (l || r) && (u || d) ? '+' : u || d ? '|' : l == 2 || r == 2 ? '=' :
		    l || r ? '-' : ' ';
	o->line[at] = c;
}

/* What a cell has of a line at its bottom or top */
static int
ruled(const struct table *t, int row, int c)
{
	const struct tcell *k;

	if (c < 0 || c >= t->columns)
		return 0;
	if (t->row[row].rule)
		return t->row[row].rule;
	k = &t->row[row].cell[c];
	return k->inside ? 0 : k->kind == CELL_LINE ? 1 : k->kind == CELL_DOUBLE ? 2 : 0;
}

/* The bar to the right of column c, or left of the first with -1 */
static int
bar(const struct table *t, int row, int c)
{
	const struct trow *w;

	if (t->frame && (c < 0 || c == t->columns - 1))
		return t->thin ? 1 : t->frame;
	if (row < 0 || row >= t->rows)
		return 0;
	w = &t->row[row];
	if (c < 0)
		return w->bar;
	if (c == t->columns - 1)
		return w->cell[c].bar;
	if (w->cell[c + 1].kind == CELL_ACROSS)
		return 0;
	return w->cell[c].bar ? w->cell[c].bar : t->every;
}

/* The next row up or down that isn't a line itself */
static int
beside(const struct table *t, int row, int step)
{
	do
		row += step;
	while (row >= 0 && row < t->rows && t->row[row].rule);
	return row;
}

/*
 * The lines across in a row: between the rows up and down, of one kind everywhere if rule isn't 0,
 * or else what the row has. Lines that are data only go as far as there's a bar.
 */
static void
put_line(struct out *o, const int *x, const int *joints, const struct table *t, int row, int up,
    int down, int rule)
{
	int n = t->columns, kinds[n + 2];
	bool left[n + 2], right[n + 2];

	/* kinds[c + 1] is that of column c. */
	memset(kinds, 0, sizeof(kinds));
	memset(left, 0, sizeof(left));
	memset(right, 0, sizeof(right));
	for (int c = 0; c < n; c++) {
		bool data = !rule && !t->row[row].rule && t->row[row].cell[c].of_data;

		/* A cell that goes on below has no line through it. */
		if ((rule || t->row[row].rule) && down >= 0 && down < t->rows &&
		    t->row[down].cell[c].kind == CELL_DOWN)
			continue;
		kinds[c + 1] = rule ? rule : ruled(t, row, c);
		left[c + 1] = kinds[c + 1] && (!data || bar(t, row, c - 1));
		right[c + 1] = kinds[c + 1] && (!data || bar(t, row, c));
	}
	for (int c = 0; c < n; c++) {
		int from = x[c], to = x[c] + t->width[c];

		if (left[c + 1])
			from = joints[c] >= 0 ? joints[c] + 1 : x[c];
		if (right[c + 1])
			to = joints[c + 1] >= 0 ? joints[c + 1] : c == n - 1 ? to + 1 : x[c + 1];
		for (int i = from; kinds[c + 1] && i < to; i++)
			joint(o, i, kinds[c + 1], kinds[c + 1], 0, 0, false);
	}
	for (int c = 0; c <= n; c++) {
		int l = right[c] ? kinds[c] : 0, r = left[c + 1] ? kinds[c + 1] : 0;

		if (joints[c] >= 0 && (l || r || rule || t->row[row].rule))
			joint(o, joints[c], l, r, up == NONE ? 0 : bar(t, up, c - 1),
			    down == NONE ? 0 : bar(t, down, c - 1), c && c < n);
	}
}

static void
put_edge(struct out *o, int from, int to)
{
	for (int i = from + 1; i < to; i++)
		joint(o, i, 1, 1, 0, 0, false);
	joint(o, from, 1, 1, 1, 1, false);
	joint(o, to, 1, 1, 1, 1, false);
	o->line_n = (size_t)to + 1;
	flush(o);
}

static void
put_table(struct out *o, struct table *t)
{
	int n = t->columns, before[n], after[n], x[n + 1], joints[n + 1], start, total, edges = 0;
	bool first = false, last = false;
	size_t room_for;

	newline(o);
	o->fresh = false;
	memset(before, 0, sizeof(before));
	memset(after, 0, sizeof(after));
	for (int i = 0; i < t->rows; i++) {
		first |= bar(t, i, -1) > 0;
		last |= bar(t, i, n - 1) > 0;
	}
	edges = first || last ? 2 : 0;
	t->thin = !o->utf8;
	widths(o, t, before, after, edges);
	total = first ? 2 : 0;
	for (int c = 0; c < n; c++)
		total += t->width[c] + (c < n - 1 ? t->gap[c] : 0);
	total += last ? 2 : 0;
	start = o->left;
	if (t->centred && o->right - o->left > total)
		start += (o->right - o->left - total) / 2;
	joints[0] = first ? start : -1;
	x[0] = start + (first ? 2 : 0);
	for (int c = 0; c < n; c++) {
		int end = x[c] + t->width[c];

		x[c + 1] = end + t->gap[c];
		joints[c + 1] = c == n - 1 ? last ? end + 1 : -1 : t->gap[c] ? end + t->gap[c] / 2 : -1;
	}
	room_for = (size_t)(x[n - 1] + t->width[n - 1] + 5);
	for (int i = -1; i <= t->rows; i++) {
		struct laid l[n];
		int high = 1;
		bool edge = i < 0 || i == t->rows, lines = false;

		if (edge && !t->frame)
			continue;
		room(&o->line, &o->line_room, room_for);
		for (size_t k = 0; k < o->line_room; k++)
			o->line[k] = (struct cell){ .cp = ' ' };
		if (edge) {
			put_line(o, x, joints, t, 0, i < 0 ? NONE : beside(t, t->rows, -1),
			    i < 0 ? beside(t, -1, 1) : NONE, o->utf8 ? t->frame : 1);
			o->line_n = room_for;
			if (!o->utf8 && t->frame == 2) {
				if (i < 0) {
					put_edge(o, joints[0], joints[n]);
					put_line(o, x, joints, t, 0, NONE, beside(t, -1, 1), 1);
					o->line_n = room_for;
				} else {
					flush(o);
					put_edge(o, joints[0], joints[n]);
					continue;
				}
			}
			flush(o);
			continue;
		}
		if (t->row[i].rule) {
			put_line(o, x, joints, t, i, beside(t, i, -1), beside(t, i, 1), 0);
			o->line_n = room_for;
			flush(o);
			continue;
		}
		if (t->every && i && !t->row[i - 1].rule) {
			put_line(o, x, joints, t, i, i - 1, i, 1);
			o->line_n = room_for;
			flush(o);
			for (size_t k = 0; k < room_for; k++)
				o->line[k] = (struct cell){ .cp = ' ' };
		}
		for (int c = 0; c < n; c++) {
			struct tcell *k = &t->row[i].cell[c];
			int end = span_end(t, &t->row[i], c);

			lay_out(o, k, x[end] + t->width[end] - x[c], &l[c]);
			if (k->kind == CELL_NUMBER && k->text && !k->block)
				l[c].before = point(t, k->text);
			if (l[c].lines > high)
				high = l[c].lines;
			lines |= k->kind == CELL_LINE || k->kind == CELL_DOUBLE;
		}
		for (int h = 0; h < high; h++) {
			for (size_t k = 0; k < room_for; k++)
				o->line[k] = (struct cell){ .cp = ' ' };
			for (int c = -1; c < n; c++)
				if (joints[c + 1] >= 0 && bar(t, i, c))
					joint(o, joints[c + 1], 0, 0, bar(t, i, c), bar(t, i, c),
					    c >= 0 && c < n - 1);
			if (lines && !h)
				put_line(o, x, joints, t, i, i, i, 0);
			for (int c = 0, used = 0; c < n; c++) {
				struct tcell *k = &t->row[i].cell[c];
				int end = span_end(t, &t->row[i], c), at = x[c];
				int over = x[end] + t->width[end] - x[c];

				if (!h && k->inside)
					for (int j = 0; j < t->width[c]; j++)
						joint(o, x[c] + j, k->kind == CELL_LINE ? 1 : 2,
						    k->kind == CELL_LINE ? 1 : 2, 0, 0, false);
				if (h >= l[c].lines)
					continue;
				over -= (int)l[c].n[h];
				if (over > 0 && k->kind == CELL_CENTRE)
					at += over / 2;
				else if (over > 0 && k->kind == CELL_RIGHT)
					at += over;
				else if (k->kind == CELL_NUMBER && !k->block && has_digit(k->text))
					at += (t->width[c] - before[c] - after[c] + 1) / 2 +
					    before[c] - l[c].before;
				else if (over > 0 && k->kind == CELL_NUMBER && !k->block)
					at += (over + 1) / 2;
				if (at < used)
					at = used;
				used = at + (int)l[c].n[h];
				room(&o->line, &o->line_room, (size_t)at + l[c].n[h] + 1);
				memcpy(o->line + at, l[c].line[h], l[c].n[h] * sizeof(**l[c].line));
			}
			o->line_n = o->line_room;
			flush(o);
		}
		for (int c = 0; c < n; c++)
			free_laid(&l[c]);
	}
	o->glue = true;
}

const struct out_to paper = {
	.start = start, .finish = finish, .heading = heading, .words = words,
	.newline = newline, .line = line, .space = space, .span = span, .block = block, .list = list,
	.table = put_table,
};
