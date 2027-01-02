/* SPDX-License-Identifier: 0BSD */
/* Strings that grow, and what the escapes of roff(7) in a text mean. */
#include <err.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "man.h"
#include "names.h"

void
add(struct buf *b, const char *s, size_t n)
{
	if (b->n + n + 1 > b->room) {
		b->room = (b->n + n + 1) * 2;
		if (b->room < 64)
			b->room = 64;
		if (!(b->s = realloc(b->s, b->room)))
			err(6, NULL);
	}
	if (n)
		memcpy(b->s + b->n, s, n);
	b->n += n;
	b->s[b->n] = '\0';
}

void
adds(struct buf *b, const char *s)
{
	add(b, s, strlen(s));
}

void
addc(struct buf *b, int c)
{
	char one = (char)c;

	add(b, &one, 1);
}

/* In UTF-8 */
void
add_rune(struct buf *b, uint32_t c)
{
	char s[4];
	size_t n = 0;

	if (c < 0x80) {
		s[n++] = (char)c;
	} else if (c < 0x800) {
		s[n++] = (char)(0xc0 | c >> 6);
	} else if (c < 0x10000) {
		s[n++] = (char)(0xe0 | c >> 12);
		s[n++] = (char)(0x80 | (c >> 6 & 0x3f));
	} else {
		s[n++] = (char)(0xf0 | c >> 18);
		s[n++] = (char)(0x80 | (c >> 12 & 0x3f));
		s[n++] = (char)(0x80 | (c >> 6 & 0x3f));
	}
	if (c >= 0x80)
		s[n++] = (char)(0x80 | (c & 0x3f));
	add(b, s, n);
}

void *
grab(size_t n, size_t size)
{
	void *p = calloc(n ? n : 1, size);

	if (!p)
		err(6, NULL);
	return p;
}

char *
copy(const char *s, size_t n)
{
	char *p = grab(n + 1, 1);

	if (n)
		memcpy(p, s, n);
	return p;
}

/* One character of UTF-8, or a byte of Latin-1 if it isn't that. */
size_t
rune(const char *s, uint32_t *cp)
{
	const unsigned char *u = (const unsigned char *)s;
	size_t n = *u < 0x80 ? 1 : *u >= 0xc2 && *u < 0xe0 ? 2 : (*u & 0xf0) == 0xe0 ? 3 :
	    *u >= 0xf0 && *u < 0xf5 ? 4 : 0;

	*cp = *u;
	if (n < 2)
		return 1;
	*cp = *u & (0x7f >> n);
	for (size_t i = 1; i < n; i++) {
		if ((u[i] & 0xc0) != 0x80) {
			*cp = *u;
			return 1;
		}
		*cp = *cp << 6 | (u[i] & 0x3f);
	}
	return n;
}

static int
by_name(const void *key, const void *glyph)
{
	return strcmp(key, ((const struct glyph *)glyph)->name);
}

static const struct glyph *
glyph_named(const char *s, size_t n)
{
	char name[32];

	if (n >= sizeof(name))
		return NULL;
	memcpy(name, s, n);
	name[n] = '\0';
	return bsearch(name, glyphs, COUNT(glyphs), sizeof(*glyphs), by_name);
}

const char *
in_ascii(uint32_t cp)
{
	static const struct { uint32_t cp; const char *s; } more[] = {
		{ 0xa0, " " }, { 0xad, "" }, { 0x2010, "-" }, { 0x2011, "-" },
		{ 0x2012, "-" }, { 0x2015, "--" }, { 0x2018, "`" }, { 0x2026, "..." },
		{ 0x200b, "" }, { 0x2192, "->" }, { 0x2500, "-" }, { 0x2502, "|" },
	};

	for (size_t i = 0; i < COUNT(glyphs); i++)
		if (glyphs[i].cp == cp)
			return glyphs[i].ascii;
	for (size_t i = 0; i < COUNT(more); i++)
		if (more[i].cp == cp)
			return more[i].s;
	/* Latin letters without what's above or below them */
	if (cp >= 0x100 && cp < 0x180) {
		static const char plain[] = "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiJjJjKkkLlLlLlL"
		    "lLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
		static char one[2];

		one[0] = plain[cp - 0x100];
		return one;
	}
	return "<?>";
}

static const char *
pair(const char *const (*list)[2], size_t count, const char *s, size_t n)
{
	for (size_t i = 0; i < count; i++)
		if (!strncmp(list[i][0], s, n) && !list[i][0][n])
			return list[i][1];
	return NULL;
}

const char *
name_of_string(const char *s, size_t n)
{
	return pair(strings, COUNT(strings), s, n);
}

const char *
name_of_library(const char *s)
{
	return strncmp(s, "lib", 3) ? NULL :
	    pair(libraries, COUNT(libraries), s + 3, strlen(s + 3));
}

const char *
name_of_standard(const char *s)
{
	return pair(standards, COUNT(standards), s, strlen(s));
}

/* A font's name as in \f or .ft: one of the kinds, -1 for the one before, or -2. */
int
font_named(const char *s, size_t n)
{
	static const struct { const char *name; int font; } all[] = {
		{ "", -1 }, { "P", -1 }, { "R", ROMAN }, { "1", ROMAN }, { "CW", ROMAN },
		{ "CR", ROMAN }, { "B", BOLD }, { "3", BOLD }, { "CB", BOLD },
		{ "I", ITALIC }, { "2", ITALIC }, { "CI", ITALIC }, { "BI", BOTH },
		{ "4", BOTH }, { "CBI", BOTH },
	};

	for (size_t i = 0; i < COUNT(all); i++)
		if (strlen(all[i].name) == n && !strncmp(all[i].name, s, n))
			return all[i].font;
	return -2;
}

/*
 * What a name or argument after an escape is, and where it ends: x, (xx, [any], or, if quoted,
 * 'any' with any character for the quotes.
 */
static const char *
argument(const char *p, bool quoted, const char **arg, size_t *len)
{
	const char *end;

	*arg = p;
	*len = 0;
	if (!*p)
		return p;
	if (quoted || *p == '[') {
		char last = quoted ? *p : ']';

		for (end = *arg = ++p; *end && *end != last; end++)
			if (*end == '\\' && end[1])
				end++;
		*len = (size_t)(end - p);
		return *end ? end + 1 : end;
	}
	if (*p == '(') {
		*arg = ++p;
		while (*len < 2 && p[*len])
			++*len;
		return p + *len;
	}
	*len = *p == '\\' && p[1] ? 2 : 1;
	return p + *len;
}

/* \s is the odd one: +1, 1, 10 to 39, (10, +(10, [+1], '+1' */
static const char *
size(const char *p)
{
	const char *arg;
	size_t n;
	bool sign = *p == '+' || *p == '-';

	if (sign)
		p++;
	if (*p == '\'' || *p == '(' || *p == '[')
		return argument(p, *p == '\'', &arg, &n);
	if (*p >= '1' && *p <= '3' && p[1] >= '0' && p[1] <= '9' && !sign)
		return p + 2;
	return *p >= '0' && *p <= '9' ? p + 1 : p;
}

static void
as_char(struct esc *e, uint32_t cp, const char *ascii)
{
	e->kind = E_CHAR;
	e->cp = cp;
	e->ascii = ascii;
}

static void
special(struct esc *e, const char *s, size_t n)
{
	const struct glyph *g = glyph_named(s, n);
	char *end;

	if (g) {
		as_char(e, g->cp, g->ascii);
	} else if (n > 4 && *s == 'u') {
		unsigned long cp = strtoul(s + 1, &end, 16);

		if (end == s + n && cp >= 0x20 && (cp < 0x7f || cp >= 0xa0) && cp < 0x110000 &&
		    (cp < 0xd800 || cp >= 0xe000))
			as_char(e, (uint32_t)cp, cp < 0x7f ? NULL : in_ascii((uint32_t)cp));
	} else if (n == 1 && *s > ' ') {
		as_char(e, (unsigned char)*s, NULL);
	}
}

/* Reads the escape whose backslash is right before p, and gives what comes after it. */
const char *
esc_read(const char *p, struct esc *e)
{
	long units = 0;
	char c = *p;

	memset(e, 0, sizeof(*e));
	if (!c)
		return p;
	p++;
	switch (c) {
	case '(':
	case '[':
		p = argument(p - 1, false, &e->arg, &e->len);
		special(e, e->arg, e->len);
		return p;
	case 'C':
		p = argument(p, true, &e->arg, &e->len);
		special(e, e->arg, e->len);
		return p;
	case 'N':
		p = argument(p, true, &e->arg, &e->len);
		e->n = atoi(e->arg);
		if (e->n > 0x20 && e->n < 0x7f)
			as_char(e, (uint32_t)e->n, NULL);
		return p;
	case 'f':
		p = argument(p, false, &e->arg, &e->len);
		if ((e->n = font_named(e->arg, e->len)) != -2)
			e->kind = E_FONT;
		return p;
	case 'F': case 'g': case 'k': case 'M': case 'm': case 'n': case 'Y': case '*':
	case 'V': case '$':
		return argument(p, false, &e->arg, &e->len);
	case 'A': case 'b': case 'B': case 'D': case 'H': case 'L': case 'R': case 'S':
	case 'v': case 'w': case 'x': case 'X': case 'Z':
		return argument(p, true, &e->arg, &e->len);
	case 'h':
		p = argument(p, true, &e->arg, &e->len);
		e->from_left = *e->arg == '|';
		if (roff_length(e->arg + e->from_left, (int)e->len - e->from_left, 'm', &units))
			e->kind = E_MOVE;
		e->n = (int)(units / PER_COLUMN);
		return p;
	case 'l': {
		const char *s;
		struct esc inner;

		p = argument(p, true, &e->arg, &e->len);
		for (s = e->arg; s < e->arg + e->len && strchr("0123456789.+-cifPvmnuMp", *s); s++)
			;
		if (s < e->arg + e->len || !e->len) {
			/* The last one is what the line is of, unless it's a unit. */
			if (*s == '\\') {
				esc_read(s + 1, &inner);
				if (inner.kind == E_CHAR)
					as_char(e, inner.cp, inner.ascii);
			} else if (*s) {
				as_char(e, (unsigned char)*s, NULL);
			}
		}
		if (e->kind != E_CHAR)
			as_char(e, '_', NULL);
		if (!roff_length(e->arg, (int)(s - e->arg), 'm', &units))
			units = 0;
		e->kind = E_LINE;
		e->n = (int)(units / PER_COLUMN);
		return p;
	}
	case 'o':
		p = argument(p, true, &e->arg, &e->len);
		e->kind = E_LAST;
		return p;
	case 'O':
		if (*p == '[')
			return argument(p, false, &e->arg, &e->len);
		e->kind = *p == '0' || *p == '1' ? E_LEFT_OUT : E_NOTHING;
		e->n = *p == '0';
		return *p ? p + 1 : p;
	case 's':
		return size(p);
	case 'z':
		e->kind = E_ABOVE;
		return p;
	case 'c':
		e->kind = E_GLUE;
		return p;
	case 'p':
		e->kind = E_END;
		return p;
	case ' ': case '~': case '0':
		e->kind = E_BLANK;
		return p;
	case ':': case '&': case ')': case '%': case '|': case '^': case ',': case '/': case '{':
	case '}': case 'a': case 'd': case 'u': case 'r': case 't': case '!': case '?':
		return p;
	case 'e': case '\\':
		as_char(e, '\\', NULL);
		return p;
	case '-':
		as_char(e, '-', NULL);
		return p;
	case '\'':
		as_char(e, 0xb4, "'");
		return p;
	case '`':
		as_char(e, '`', NULL);
		return p;
	case '_':
		as_char(e, '_', NULL);
		return p;
	case 'E':
		return esc_read(p, e);
	default:
		p--;
		p += rune(p, &e->cp);
		as_char(e, e->cp, e->cp < 0x80 ? NULL : in_ascii(e->cp));
		return p;
	}
}

/* How many columns it takes. */
bool only_ascii;	/* what's shown, where a sign can take several columns */

int
columns(const char *s)
{
	int n = 0;
	uint32_t cp;
	struct esc e;

	while (*s) {
		if (*s != '\\') {
			s += rune(s, &cp);
			n++;
			continue;
		}
		s = esc_read(s + 1, &e);
		if (e.kind == E_CHAR && only_ascii && e.cp >= 0x80) {
			const char *is = e.ascii ? e.ascii : in_ascii(e.cp);

			n += is[0] && is[1] == '\b' ? 1 : (int)strlen(is);
		} else if (e.kind == E_CHAR || e.kind == E_BLANK || e.kind == E_LAST)
			n++;
		else if (e.kind == E_MOVE)
			n += e.n;
		else if (e.kind == E_ABOVE)
			n--;
	}
	return n < 0 ? 0 : n;
}

/* An ending line of a sentence, which gets two blanks after it. */
bool
ends_sentence(const char *s)
{
	size_t n = strlen(s), all = n;

	while (n && strchr("\"')]", s[n - 1]))
		n--;
	if (n && n < all) {
		size_t dots = n;

		while (dots && strchr(".!?", s[dots - 1]))
			dots--;
		if (!dots || s[dots - 1] == ' ' ||
		    (dots > 1 && s[dots - 1] == '&' && s[dots - 2] == '\\'))
			return false;
	}
	return n && strchr(".!?", s[n - 1]) && !(n > 1 && s[n - 2] == '\\');
}

bool
letter_of(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

/* Puts equations that are within a line of text in their place. */
char *
with_equations(struct out *o, const char *s)
{
	struct buf b = { 0 };
	const char *end;

	for (;;) {
		const char *at = strchr(s, o->delims[0]);

		if (!at || !(end = strchr(at + 1, o->delims[1])))
			break;
		add(&b, s, (size_t)(at - s));
		if (end > at + 1) {
			char *in = copy(at + 1, (size_t)(end - at - 1));

			equation(o, in, &b);
			free(in);
		}
		s = end + 1;
	}
	adds(&b, s);
	return b.s;
}

void
as_plain(struct out *o, const char *s, struct buf *b)
{
	while (*s) {
		struct esc e = { .kind = E_CHAR };
		const char *instead;
		size_t n = 1;

		if (*s == '\\')
			n = (size_t)(esc_read(s + 1, &e) - s);
		else
			n = rune(s, &e.cp);
		if (o->roff && (instead = roff_instead(o->roff, s, n))) {
			struct roff *r = o->roff;

			o->roff = NULL;
			as_plain(o, instead, b);
			o->roff = r;
		} else if (e.kind == E_BLANK || (e.kind == E_MOVE && e.n > 0) || *s == '\t') {
			addc(b, ' ');
		} else if (e.kind == E_GLUE) {
			o->glue = true;
		} else if (e.kind == E_ABOVE) {
			while (b->n && (b->s[--b->n] & 0xc0) == 0x80)
				;
		} else if (e.kind == E_CHAR && e.cp >= ' ') {
			add_rune(b, e.cp);
		}
		s += n;
	}
	add(b, "", 0);
}

void
out_font(struct out *o, int font)
{
	int now = o->font;

	o->font = font < 0 ? o->font_before : font;
	if (font == ITALIC && o->heading)
		o->font |= BOLD;
	o->font_before = now;
}

/* A line of text, as it is between macros */
void
out_line(struct out *o, char *s)
{
	size_t n = strlen(s), blanks;

	while (n && (s[n - 1] == ' ' || s[n - 1] == '\t') && !(n > 1 && s[n - 2] == '\\'))
		s[--n] = '\0';
	if (!n) {
		if (o->as_is || !o->fresh)
			o->to->space(o, 1);
		return;
	}
	blanks = strspn(s, " ");
	if (blanks && !o->as_is && o->tocol >= 0) {
		o->tocol += (int)blanks;	/* right after a tag */
		s += blanks;
	} else if (blanks && !o->as_is) {
		o->to->newline(o);
		o->once = o->left + (int)blanks;
		s += blanks;
	}
	o->hyphens = true;
	if (o->delims[0] && !o->delims_off && strchr(s, o->delims[0])) {
		char *with = with_equations(o, s);

		o->to->words(o, with);
		free(with);
	} else {
		o->to->words(o, s);
	}
	o->hyphens = false;
	if (o->as_is) {
		if (!o->glue && !o->to->line(o))
			o->to->space(o, 1);
	} else if (!o->glue) {
		o->sentence = ends_sentence(s);
	}
	if (o->counted && !--o->counted) {
		o->to->newline(o);
		o->centred = o->to_right = false;
		o->as_is = o->was_as_is;
	}
}

/* +n, -n or n */
static int
change(const char *s, char unit, int from)
{
	long v;
	bool sign = *s == '+' || *s == '-';

	if (!roff_length(s, (int)strcspn(s, " \t"), unit, &v))
		return from;
	return (sign ? from : 0) + (int)((v + (v < 0 ? -PER_COLUMN : PER_COLUMN) / 2) / PER_COLUMN);
}

static void
tab_stops(struct out *o, const char *s)
{
	int last = 0, *again = NULL;

	o->tabs_n = o->tabs_again = 0;
	while (*s) {
		size_t n = strcspn(s, " \t");

		if (*s == 'T' && n == 1) {
			again = &o->tabs_again;
		} else if (n && again) {
			if (!*again)
				*again = change(s + (*s == '+'), 'm', 0);
		} else if (n && o->tabs_n < (int)COUNT(o->tabs)) {
			last = *s == '+' ? last + change(s + 1, 'm', 0) : change(s, 'm', 0);
			o->tabs[o->tabs_n++] = last;
		}
		s += n;
		s += strspn(s, " \t");
	}
}

/* The requests of roff(7) that have to do with the layout. Tells if it was one. */
bool
out_request(struct out *o, const char *k, char *s)
{
	long v;
	int n;

	if (!strcmp(k, "br") || !strcmp(k, "brp")) {
		if (!o->fresh)
			o->to->newline(o);
	} else if (!strcmp(k, "sp")) {
		v = PER_LINE;
		if (*s)
			roff_length(s, (int)strcspn(s, " "), 'v', &v);
		if (!o->fresh)
			o->to->space(o, v < 0 ? 0 : (int)((v + PER_LINE / 2) / PER_LINE));
	} else if (!strcmp(k, "ft")) {
		if ((n = font_named(s, strcspn(s, " "))) != -2)
			out_font(o, n);
	} else if (!strcmp(k, "nf")) {
		o->to->newline(o);
		o->as_is = true;
	} else if (!strcmp(k, "fi")) {
		o->to->newline(o);
		o->as_is = false;
	} else if (!strcmp(k, "ti")) {
		o->to->newline(o);
		o->once = change(s, 'm', o->left);
	} else if (!strcmp(k, "ta")) {
		tab_stops(o, s);
	} else if (!strcmp(k, "ce") || !strcmp(k, "rj")) {
		o->to->newline(o);
		n = *s ? atoi(s) : 1;
		if (!o->counted)
			o->was_as_is = o->as_is;
		o->counted = n > 0 ? n : 0;
		o->centred = n > 0 && *k == 'c';
		o->to_right = n > 0 && *k == 'r';
		o->as_is = n > 0 || o->was_as_is;
	} else if (!strcmp(k, "ll")) {
		o->to->newline(o);
		o->right = *s ? change(s, 'm', o->right) : o->width;
	} else if (!strcmp(k, "po") || !strcmp(k, "mc")) {
		;
	} else {
		return false;
	}
	return true;
}
