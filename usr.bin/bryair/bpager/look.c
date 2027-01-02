/* SPDX-License-Identifier: 0BSD */
/*
 * What lines look like. Bold and underline from manual pages, and colours, are
 * understood and drawn afresh. Any other control character is shown and not sent to
 * the terminal.
 */
#include <ctype.h>
#include <regex.h>

#include "pager.h"

static struct look {
	bool set, plus;		/* plus: and as it was, too. */
	struct style style;
} looks[128];

/* The numbers of "ESC [ 1 ; 31 m" change st. */
static void
apply_sgr(struct style *st, const char *p, const char *end)
{
	static const struct {
		int number, on, off;
	} flags[] = {
		{ 1, BOLD, 0 }, { 2, DIM, 0 }, { 3, ITALIC, 0 }, { 4, UNDERLINE, 0 },
		{ 5, BLINK, 0 }, { 7, REVERSE, 0 }, { 22, 0, BOLD | DIM },
		{ 23, 0, ITALIC }, { 24, 0, UNDERLINE }, { 25, 0, BLINK },
		{ 27, 0, REVERSE },
	};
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
		else if (a < 30) {
			for (size_t k = 0; k < KNOWN(flags); k++)
				if (flags[k].number == a)
					st->flags = (st->flags | flags[k].on) &
					    ~flags[k].off;
		} else if (a <= 37 || (a >= 40 && a <= 47))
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
		} else if ((a == 38 || a == 48) && i + 4 < n && arg[i + 1] == 2) {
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
		for (i = 2; i < n && (isdigit((unsigned char)p[i]) || p[i] == ';' ||
		    p[i] == ':'); i++)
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

/* ---- Patterns ---- */

bool
pattern_set(struct pattern *p, const char *s, bool plain)
{
	bool upper = false;
	int flags = REG_EXTENDED, e;
	regex_t *r = NULL;
	char *copy = strdup(s);

	for (const char *c = s; *c; c++)
		if (isupper((unsigned char)*c))
			upper = true;
	if (opt.icase == 2 || (opt.icase && !upper))
		flags |= REG_ICASE;
	if (plain || !strpbrk(s, "^$.[]()|*+?{}\\")) {
		if (!(flags & REG_ICASE))
			goto done;
		flags ^= REG_EXTENDED;
		/* Without these, all of the others are plain in the old kind. */
		if (strpbrk(s, "^$.[*\\")) {
			char *q = malloc(2 * strlen(s) + 1), *to = q;

			if (q) {
				for (const char *c = s; *c; c++) {
					if (strchr("^$.[*\\", *c))
						*to++ = '\\';
					*to++ = *c;
				}
				*to = '\0';
				free(copy);
				copy = q;
			}
		}
	}
	if (!(r = malloc(sizeof(*r))) || !copy || (e = regcomp(r, copy, flags))) {
		if (r && copy)
			(void)regerror(e, r, message, sizeof(message));
		free(r);
		free(copy);
		return false;
	}
done:
	if (p->regex)
		regfree(p->regex);
	free(p->regex);
	free(p->text);
	p->regex = r;
	p->text = copy;
	return true;
}

/* A match after from, at a up to b. s ends with a zero byte or a line's end. */
bool
pattern_find(const struct pattern *p, const char *s, size_t n, size_t from, size_t *a,
    size_t *b)
{
	regmatch_t m = { .rm_so = (regoff_t)from, .rm_eo = (regoff_t)n };

	if (!p->text || from > n)
		return false;
	if (!p->regex) {
		const char *at = memmem(s + from, n - from, p->text, strlen(p->text));

		if (!at)
			return false;
		*a = (size_t)(at - s);
		*b = *a + strlen(p->text);
		return true;
	}
	if (regexec(p->regex, s, 1, &m, REG_STARTEND | (from ? REG_NOTBOL : 0)))
		return false;
	*a = (size_t)m.rm_so;
	*b = (size_t)m.rm_eo;
	return true;
}

bool
pattern_fits(const struct pattern *p, const char *s, size_t n)
{
	size_t a, b;

	return pattern_find(p, s, n, 0, &a, &b) != p->not;
}

/* ---- From bytes to glyphs ---- */

static void
glyph_add(struct shape *s, const char *p, size_t n, int width, struct style st)
{
	s->text = grow(s->text, &s->cap, s->len + n + 1, 1);
	memcpy(s->text + s->len, p, n);
	if (!width && s->n)		/* An accent for the one before it. */
		s->g[s->n - 1].len += n;
	else {
		s->g = grow(s->g, &s->room, s->n + 1, sizeof(*s->g));
		s->g[s->n++] = (struct glyph){ s->len, n, width, st };
	}
	s->len += n;
	s->text[s->len] = '\0';
	s->width += width;
}

static void
style_add(struct style *st, int flag, char kind)
{
	const struct look *l = &looks[(unsigned char)kind];

	if (!l->set || l->plus)
		st->flags |= flag;
	if (l->set) {
		st->flags |= l->style.flags;
		if (l->style.fg >= 0)
			st->fg = l->style.fg;
		if (l->style.bg >= 0)
			st->bg = l->style.bg;
	}
}

static int
tab_width(int column)
{
	int last = opt.tabs[opt.tab_count - 1], step = last;

	for (int i = 0; i < opt.tab_count; i++)
		if (column < opt.tabs[i])
			return opt.tabs[i] - column;
	if (opt.tab_count > 1)
		step -= opt.tabs[opt.tab_count - 2];
	return step - (column - last) % step;
}

static void
glyphs_make(struct shape *s, const char *p, size_t n)
{
	struct style st = { 0, -1, -1 };
	size_t k;
	uint32_t c;
	int w;

	s->len = s->n = s->rows = 0;
	s->width = 0;
	s->found = false;
	s->text = grow(s->text, &s->cap, 1, 1);
	s->text[0] = '\0';
	if (n && p[n - 1] == '\r' && !opt.control)
		n--;
	for (; n; p += k, n -= k) {
		struct style now = st;
		size_t k2;
		uint32_t c2;
		int w2;

		if (*p == '\033' && (k = escape(p, n, &st)))
			continue;
		k = utf8_read(p, n, &c, &w);
		if (c == '\t' && !opt.control) {
			glyph_add(s, p, 1, tab_width(s->width), now);
			continue;
		}
		/* "x\bx" is a bold x, and "_\bx" an underlined one. */
		while (n > k + 1 && p[k] == '\b' && c >= ' ' && !opt.control) {
			k2 = utf8_read(p + k + 1, n - k - 1, &c2, &w2);
			if (c2 < ' ' || c2 == UTF8_BAD)
				break;
			if (c == c2)
				style_add(&now, BOLD, 'd');
			else if (c == '_' || c2 == '_')
				style_add(&now, UNDERLINE, 'u');
			if (c2 == '_' && c != '_') {
				/* Keep the letter, and skip the underscore. */
				glyph_add(s, p, k, w, now);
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
			now.flags |= REVERSE;
			glyph_add(s, p, 1, c == UTF8_BAD ? 4 : 2, now);
		} else
			glyph_add(s, p, k, w, now);
next:		;
	}
}

/* What searches look at: the text alone. */
const char *
look_plain(const char *p, size_t n, size_t *len)
{
	static struct shape plain;

	if (!memchr(p, '\033', n) && !memchr(p, '\b', n)) {
		*len = n && p[n - 1] == '\r' ? n - 1 : n;
		return p;
	}
	glyphs_make(&plain, p, n);
	*len = plain.len;
	return plain.text;
}

int
look_gutter(void)
{
	return (opt.status ? opt.status_width : 0) +
	    (opt.numbers == 2 ? opt.number_width + 1 : 0);
}

void
look_line(struct shape *s, size_t index)
{
	struct line l = text_line(index);
	size_t n, a, b, from = 0, g = 0, space = 0;
	const char *p = text_bytes(l.at, l.len, &n);
	int column = 0, room = term_cols - look_gutter();

	glyphs_make(s, p, l.len < n ? l.len : n);
	if (room < 2)
		room = 2;
	s->row = grow(s->row, &s->row_room, 1, sizeof(*s->row));
	s->row[s->rows++] = 0;
	for (size_t i = 0; i < s->n && !opt.chop && !opt.header && !opt.header_cols;
	    i++) {
		if (column + s->g[i].width > room && i > s->row[s->rows - 1]) {
			if (opt.wrap_words && space > s->row[s->rows - 1] &&
			    s->text[s->g[i].at] != ' ')
				i = space;
			s->row = grow(s->row, &s->row_room, s->rows + 1,
			    sizeof(*s->row));
			s->row[s->rows++] = i;
			column = 0;
		}
		column += s->g[i].width;
		if (strchr(" \t", s->text[s->g[i].at]))
			space = i + 1;
	}

	if (!pattern.text || pattern.not)
		return;
	while (pattern_find(&pattern, s->text, s->len, from, &a, &b)) {
		s->found = true;
		if (!highlight)
			break;
		while (g < s->n && s->g[g].at + s->g[g].len <= a)
			g++;
		for (; g < s->n && s->g[g].at < b; g++)
			s->g[g].style.flags |= MATCH;
		if ((from = b > a ? b : b + 1) > s->len)
			break;
	}
}

/* ---- Drawing ---- */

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
put_style(struct style st)
{
	static const char *const codes[] = { ";1", ";4", ";7", ";3", ";2", ";5" };

	/* A match in reversed text has to stand out as well. */
	if (st.flags & MATCH) {
		const struct look *l = &looks[looks['S'].set && opt.colors ? 'S' : 's'];

		if (l->set)
			st = l->style;
		else
			st.flags ^= REVERSE;
	}
	term_puts("\033[0");
	for (size_t i = 0; i < KNOWN(codes); i++)
		if (st.flags & 1 << i)
			term_puts(codes[i]);
	put_color(st.fg, 30);
	put_color(st.bg, 40);
	term_puts("m");
}

/* In the style of a part of the screen: P is the prompt, E messages, N numbers. */
void
look_put(const char *part, const char *s)
{
	struct style st = { *part == 'N' || *part == 'T' ? DIM : REVERSE, -1, -1 };
	const struct look *l = &looks[(unsigned char)*part];

	if (opt.colors && l->set)
		st = l->style;
	else if (st.flags == REVERSE && looks['s'].set)
		st = looks['s'].style;
	put_style(st);
	term_puts(s);
	term_puts("\033[m");
}

static void
put_glyph(const struct shape *s, const struct glyph *g)
{
	const char *p = s->text + g->at;
	unsigned char c = (unsigned char)*p;

	if (c == '\t' && !opt.control)
		term_printf("%*s", g->width, "");
	else if (c < ' ' || c == 0x7f)
		term_printf("^%c", c ^ 0x40);
	else if (g->width == 4)
		term_printf("<%02X>", c);
	else
		term_put(p, g->len);
}

void
look_row(const struct shape *s, size_t row)
{
	size_t i = s->row[row], end = row + 1 < s->rows ? s->row[row + 1] : s->n;
	int room = term_cols - look_gutter(), column = 0, at = 0;
	int from = opt.header_cols, to = from + shift, gone = s->width - from;
	struct style last = { 0, -1, -1 };
	bool cut = opt.chop || opt.header || opt.header_cols, mark;

	gone = gone < 0 ? 0 : gone < shift ? gone : shift;
	mark = cut && s->width - gone > room;
	for (; i < end; i++) {
		const struct glyph *g = &s->g[i];

		if (cut && at >= from && at < to) {
			at += g->width;
			continue;
		}
		at += g->width;
		if (mark && column + g->width > room - 1) {
			if (last.flags || last.fg >= 0 || last.bg >= 0)
				term_puts("\033[m");
			term_printf("%*s", room - 1 - column, "");
			look_put("R", ">");
			return;
		}
		if (column + g->width > room)
			break;
		if (g->style.flags != last.flags || g->style.fg != last.fg ||
		    g->style.bg != last.bg) {
			put_style(g->style);
			last = g->style;
		}
		put_glyph(s, g);
		column += g->width;
	}
	if (last.flags || last.fg >= 0 || last.bg >= 0)
		term_puts("\033[m");
}

/* ---- Colours that were asked for ---- */

/* As "NGk" or "d+r" or "S214.17*": what, then the letters, and then the numbers. */
bool
look_color(const char *s)
{
	static const char letters[] = "krgybmcw", marks[] = "s~u_d*l&";
	static const int flags[] = { REVERSE, UNDERLINE, BOLD, BLINK };
	struct look l = { .set = true, .style = { 0, -1, -1 } };
	int *color[] = { &l.style.fg, &l.style.bg }, n = 0;
	unsigned char kind = (unsigned char)*s++;
	const char *p;

	if (kind >= 128 || !strchr("BCEHJMNOPRSTW12345dksu", kind))
		return false;
	if (*s == '+') {
		l.plus = true;
		s++;
	}
	if (isdigit((unsigned char)*s) || *s == '.') {
		for (; n < 2; n++) {
			char *end;

			if (isdigit((unsigned char)*s))
				*color[n] = (int)(strtol(s, &end, 10) & 255);
			else
				end = (char *)(uintptr_t)s + (*s == '-');
			s = end;
			if (*s != '.')
				break;
			s++;
		}
	} else
		for (; *s && n < 2; s++, n++) {
			if ((p = strchr(letters, tolower((unsigned char)*s))))
				*color[n] = (int)(p - letters) +
				    (isupper((unsigned char)*s) ? 8 : 0);
			else if (*s != '-')
				break;
		}
	for (; *s; s++) {
		if (!(p = strchr(marks, *s)))
			return false;
		l.style.flags |= flags[(p - marks) / 2];
	}
	looks[kind] = l;
	return true;
}

/* Some have set what the terminal is sent for bold and the like. */
void
look_start(void)
{
	static const struct {
		const char *name;
		char kind;
	} caps[] = {
		{ "LESS_TERMCAP_md", 'd' }, { "LESS_TERMCAP_us", 'u' },
		{ "LESS_TERMCAP_so", 's' }, { "LESS_TERMCAP_mb", 'k' },
	};

	for (size_t i = 0; i < KNOWN(caps); i++) {
		const char *s = getenv(caps[i].name);
		struct look l = { .set = true, .style = { 0, -1, -1 } };
		size_t k;

		if (!s)
			continue;
		for (; *s == '\033' && (k = escape(s, strlen(s), &l.style)); s += k)
			;
		looks[(unsigned char)caps[i].kind] = l;
	}
}
