/* SPDX-License-Identifier: 0BSD */
/*
 * The lines of a manual page, as roff(7) has them: with lines put together, comments gone,
 * strings and registers put in, conditions decided, and the page's own macros done. What's
 * left is text, and macros for mdoc(7) and man(7).
 */
#include <err.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "man.h"

#define FAR		(1000L * PER_COLUMN)
#define DEEP		64	/* macros in macros, strings in strings */
#define MANY		200000	/* lines that macros and loops may make */
#define LONG		(1 << 20)

/* A file, or a macro that runs */
struct source {
	struct source *up;
	char *s;
	size_t at, n, line_at;
	bool macro;
	int argc, number;
	char **argv, *args;
};

/* A string or a macro */
struct text {
	struct text *next;
	char *name, *s;
	bool gone;
};

struct reg {
	struct reg *next;
	char *name;
	long value, step;
};

/* Braces of a condition that's true */
struct brace {
	bool loop;
	struct source *in;
	size_t at;
};

struct roff {
	struct source *top;
	struct text *texts;
	struct reg *regs;
	struct brace braces[DEEP];
	int depth, deep, lines;
	bool elses[DEEP];
	int else_n;
	char control, escape;
	struct buf raw, done, block;
	struct text *instead;
	char *(*load)(const char *, size_t *);
	char *after;
	int after_lines;
	char *pending;
	const char *device;
};

static bool process(struct roff *, char *, struct line *);

/* Requests that change nothing here. The rest that aren't macros are no requests at all. */
static const char *const ignored[] = {
	"ab", "ad", "af", "backtrace", "bd", "bp", "cflags", "ch", "class", "color", "cp", "cs",
	"cu", "fam", "fcolor", "fl", "fp", "fspecial", "ftr", "fzoom", "gcolor", "hc", "hcode",
	"hla", "hlm", "hpf", "hpfa", "hpfcode", "hw", "hy", "hylang", "hylen", "hym", "hypp",
	"hys", "IX", "kern", "lg", "ls", "lt", "mk", "na", "ne", "nh", "nhychar", "nroff", "pc",
	"pl", "pm", "pn", "pnr", "ps", "ptr", "pvs", "rt", "shc", "special", "ss", "sty", "sv",
	"tkf", "tm", "tm1", "tmc", "troff", "uf", "vpt", "vs", "warn", "warnscale", "wh",
	"nm", "nn", "ev", "di", "da", "em", "tc", "lc", "rd", "ecr", "ecs", "output",
};

static struct text **
find(struct text **list, const char *name, size_t n)
{
	for (; *list; list = &(*list)->next)
		if (!strncmp((*list)->name, name, n) && !(*list)->name[n])
			return list;
	return list;
}

static void
define(struct text **list, const char *name, const char *s, size_t n)
{
	struct text **t = find(list, name, strlen(name));

	if (!*t) {
		*t = grab(1, sizeof(**t));
		(*t)->name = copy(name, strlen(name));
	} else {
		free((*t)->s);
	}
	(*t)->s = copy(s, n);
	(*t)->gone = false;
}

static void
forget(struct text **list, const char *name)
{
	define(list, name, "", 0);
	(*find(list, name, strlen(name)))->gone = true;
}

static const char *
value(struct roff *r, const char *name, size_t n)
{
	struct text *t = *find(&r->texts, name, n);

	if (t)
		return t->gone ? NULL : t->s;
	if (n == 2 && !strncmp(name, ".T", 2))
		return r->device;
	return name_of_string(name, n);
}

static struct reg *
reg(struct roff *r, const char *name, size_t n, bool make)
{
	struct reg *g;

	for (g = r->regs; g; g = g->next)
		if (!strncmp(g->name, name, n) && !g->name[n])
			return g;
	if (!make)
		return NULL;
	g = grab(1, sizeof(*g));
	g->name = copy(name, n);
	g->next = r->regs;
	return r->regs = g;
}

static struct source *
macro_now(struct roff *r)
{
	struct source *s = r->top;

	while (s && !s->macro)
		s = s->up;
	return s;
}

static long
reg_value(struct roff *r, const char *name, size_t n)
{
	static const struct { const char *name; long value; } fixed[] = {
		{ ".A", 0 }, { ".g", 1 }, { ".H", PER_COLUMN }, { ".j", 0 },
		{ ".l", 78 * PER_COLUMN }, { ".T", 1 }, { ".V", PER_LINE },
	};
	struct reg *g;

	if (n == 2 && !strncmp(name, ".$", 2)) {
		struct source *s = macro_now(r);

		return s ? s->argc : 0;
	}
	for (size_t i = 0; i < COUNT(fixed); i++)
		if (n == 2 && !strncmp(fixed[i].name, name, 2))
			return fixed[i].value;
	g = reg(r, name, n, false);
	return g ? g->value : 0;
}

long
roff_register(struct roff *r, const char *name)
{
	return reg_value(r, name, strlen(name));
}

void
roff_set(struct roff *r, const char *name, long v)
{
	reg(r, name, strlen(name), true)->value = v;
}

/* A number with a unit, in the smallest units. The unit it has if it has none is given. */
static bool
number(const char **p, const char *end, char unit, long *v)
{
	double n = 0, part = 1, by;
	const char *s = *p;
	bool minus = false, digits = false;

	if (s < end && (*s == '-' || *s == '+'))
		minus = *s++ == '-';
	for (; s < end && *s >= '0' && *s <= '9'; s++, digits = true)
		n = n * 10 + (*s - '0');
	if (s < end && *s == '.')
		for (s++; s < end && *s >= '0' && *s <= '9'; s++, digits = true)
			n += (*s - '0') * (part /= 10);
	if (!digits)
		return false;
	if (s < end && *s && strchr("icPpfvmnuMs", *s))
		unit = *s++;
	switch (unit) {
	case 'i': by = 240; break;
	case 'c': by = 24000 / 254.0; break;
	case 'P': by = 40; break;
	case 'p': by = 240 / 72.0; break;
	case 'f': by = 65536; break;
	case 'v': by = PER_LINE; break;
	case 'm':
	case 'n': by = PER_COLUMN; break;
	case 'M': by = 0.24; break;
	default: by = 1; break;
	}
	n *= by;
	if (n > INT_MAX)
		n = INT_MAX;
	*v = minus ? (long)(-n) : (long)n;
	*p = s;
	return true;
}

static bool
calculate(const char **p, const char *end, char unit, bool inside, long *v)
{
	static const struct { const char *s; int op; } ops[] = {
		{ "<=", 'l' }, { ">=", 'g' }, { "==", '=' }, { "<>", '!' }, { "<?", 'm' },
		{ ">?", 'M' }, { "+", '+' }, { "-", '-' }, { "*", '*' }, { "/", '/' },
		{ "%", '%' }, { "<", '<' }, { ">", '>' }, { "=", '=' }, { "&", '&' },
		{ ":", ':' },
	};
	const char *s = *p;
	long b;
	size_t i;
	int op = 0;
	bool minus;

#define BLANKS() while (inside && s < end && (*s == ' ' || *s == '\t')) s++
	for (;;) {
		BLANKS();
		minus = false;
		if (s + 1 < end && (*s == '-' || *s == '+') && s[1] == '(')
			minus = *s++ == '-';
		if (s < end && *s == '(') {
			s++;
			if (!calculate(&s, end, unit, true, &b))
				return false;
			if (s < end && *s == ')')
				s++;
			if (minus)
				b = -b;
		} else if (!number(&s, end, unit, &b)) {
			return false;
		}
		switch (op) {
		case 0: *v = b; break;
		case '+': *v += b; break;
		case '-': *v -= b; break;
		case '*': *v *= b; break;
		case '/': *v = b ? *v / b : 0; break;
		case '%': *v = b ? *v % b : 0; break;
		case '<': *v = *v < b; break;
		case '>': *v = *v > b; break;
		case 'l': *v = *v <= b; break;
		case 'g': *v = *v >= b; break;
		case '=': *v = *v == b; break;
		case '!': *v = *v != b; break;
		case '&': *v = *v > 0 && b > 0; break;
		case ':': *v = *v > 0 || b > 0; break;
		case 'm': *v = *v < b ? *v : b; break;
		case 'M': *v = *v > b ? *v : b; break;
		}
		if (*v > INT_MAX || *v < INT_MIN)
			*v = (int)*v;
		BLANKS();
		for (i = 0; i < COUNT(ops); i++)
			if ((size_t)(end - s) >= strlen(ops[i].s) &&
			    !strncmp(s, ops[i].s, strlen(ops[i].s)))
				break;
		if (i == COUNT(ops))
			break;
		op = ops[i].op;
		s += strlen(ops[i].s);
	}
	*p = s;
	return true;
}

bool
roff_length(const char *s, int n, char unit, long *v)
{
	if (!calculate(&s, s + n, unit, false, v))
		return *v = 0, false;
	/* Nothing that's meant to be seen is larger. */
	*v = *v > FAR ? FAR : *v < -FAR ? -FAR : *v;
	return true;
}

/* Adds what the escape stands for, or the escape itself if it's one for later. */
static const char *expand_one(struct roff *, const char *, struct buf *, bool);

static void
expand(struct roff *r, const char *s, struct buf *b, bool copying)
{
	size_t n;

	if (r->deep >= DEEP)
		return;
	r->deep++;
	while (*s && b->n < LONG) {
		if (*s == '\\') {
			s = expand_one(r, s + 1, b, copying);
			continue;
		}
		n = strcspn(s, "\\");
		add(b, s, n);
		s += n;
	}
	r->deep--;
}

/* A name: x, (xx, or [any], which can have escapes of its own. */
static const char *
name(struct roff *r, const char *p, struct buf *b, bool quoted)
{
	char end = quoted ? *p : ']';

	add(b, "", 0);
	if (!*p)
		return p;
	if (quoted || *p == '[') {
		for (p++; *p && *p != end;) {
			if (*p == '\\')
				p = expand_one(r, p + 1, b, false);
			else
				addc(b, *p++);
		}
		return *p ? p + 1 : p;
	}
	if (*p == '(') {
		for (p++; *p && b->n < 2;) {
			if (*p == '\\' && p[1] && strchr("*n$", p[1]))
				p = expand_one(r, p + 1, b, false);
			else
				addc(b, *p++);
		}
		return p;
	}
	if (*p == '\\' && p[1])
		return expand_one(r, p + 1, b, false);
	addc(b, *p++);
	return p;
}

static const char *
expand_one(struct roff *r, const char *p, struct buf *b, bool copying)
{
	struct buf n = { 0 };
	struct source *m;
	const char *s;
	char text[32], c = *p, sign = 0;
	struct reg *g;
	long v;

	if (c == 'E' && p[1] && strchr("*n$", p[1]))
		c = *++p;
	switch (c) {
	case '\0':
		if (!copying)
			addc(b, '\\');
		return p;
	case '\\':
		add(b, "\\\\", copying ? 1 : 2);
		return p + 1;
	case '.':
		add(b, "\\.", copying ? 0 : 1);
		addc(b, '.');
		return p + 1;
	case '*':
		p = name(r, p + 1, &n, false);
		if ((s = strchr(n.s, ' ')))
			n.n = (size_t)(s - n.s);
		if ((s = value(r, n.s, n.n)) && r->deep < DEEP) {
			size_t from = b->n;

			expand(r, s, b, copying);
			/* A macro as a string: its lines are one here. */
			for (; from < b->n; from++)
				if (b->s[from] == '\n')
					b->s[from] = ' ';
		}
		break;
	case 'n':
		p++;
		if (*p == '+' || *p == '-')
			sign = *p++;
		p = name(r, p, &n, false);
		if (sign) {
			g = reg(r, n.s, n.n, true);
			g->value += sign == '+' ? g->step : -g->step;
		}
		snprintf(text, sizeof(text), "%ld", reg_value(r, n.s, n.n));
		adds(b, text);
		break;
	case '$':
		p = name(r, p + 1, &n, false);
		m = macro_now(r);
		if (*n.s == '*' || *n.s == '@') {
			for (int i = 0; m && i < m->argc; i++) {
				if (i)
					addc(b, ' ');
				if (*n.s == '@')
					addc(b, '"');
				adds(b, m->argv[i]);
				if (*n.s == '@')
					addc(b, '"');
			}
		} else if ((v = atol(n.s)) > 0 && m && v <= m->argc) {
			adds(b, m->argv[v - 1]);
		}
		break;
	default:
		if (copying || !strchr("wABVg", c)) {
			addc(b, '\\');
			if (c)
				addc(b, c);
			return p + 1;
		}
		p = name(r, p + 1, &n, c == 'w' || c == 'A' || c == 'B');
		if (c == 'w') {
			snprintf(text, sizeof(text), "%d", columns(n.s) * PER_COLUMN);
			adds(b, text);
		} else if (c == 'A') {
			addc(b, n.n && !strpbrk(n.s, " \t\\") ? '1' : '0');
		} else if (c == 'B') {
			s = n.s;
			addc(b, calculate(&s, n.s + n.n, 'u', false, &v) && !*s ? '1' : '0');
		} else if (c == 'V') {
			adds(b, "${");
			adds(b, n.s);
			addc(b, '}');
		}
	}
	free(n.s);
	return p;
}

static void
push(struct roff *r, char *s, size_t n, bool macro)
{
	struct source *t = grab(1, sizeof(*t));

	t->s = s;
	t->n = n;
	t->macro = macro;
	t->up = r->top;
	r->top = t;
}

static void
pop(struct roff *r)
{
	struct source *t = r->top;

	r->top = t->up;
	while (r->depth && r->braces[r->depth - 1].in == t)
		r->depth--;
	free(t->argv);
	free(t->args);
	free(t->s);
	free(t);
}

/* Gets the next line as it stands, with the ones that go on with it. */
static bool
raw(struct roff *r, bool as_is)
{
	struct source *t;
	struct buf *b = &r->raw;
	bool more = true;

	b->n = 0;
	add(b, "", 0);
	while (r->top && r->top->at >= r->top->n)
		pop(r);
	if (!(t = r->top) || ++r->lines > MANY)
		return false;
	t->line_at = t->at;
	while (more && t->at < t->n && b->n < LONG) {
		char c = t->s[t->at++];

		if (c == '\n') {
			t->number++;
			break;
		}
		if (c == '\0' || (c == '\r' && t->at < t->n && t->s[t->at] == '\n'))
			continue;
		if (r->escape != '\\' && !as_is) {
			if (c == '\\') {
				adds(b, "\\e");
				continue;
			}
			if (c == r->escape)
				c = '\\';
		}
		if (c != '\\' || !r->escape) {
			addc(b, c);
			continue;
		}
		c = t->at < t->n ? t->s[t->at++] : '\0';
		if (c == '"' || c == '#') {
			while (t->at < t->n && t->s[t->at] != '\n')
				t->at++;
			if (c == '#' && t->at < t->n)
				t->at++;
		} else if (c == '\n') {
			t->number++;
		} else {
			addc(b, '\\');
			if (c)
				addc(b, c == r->escape ? '\\' : c);
		}
	}
	return true;
}

/* Skips what a false condition has in braces. */
static void
skip_to(struct roff *r, const char *s, int depth)
{
	for (;;) {
		for (; (s = strchr(s, '\\')) && s[1]; s += 2)
			depth += s[1] == '{' ? 1 : s[1] == '}' ? -1 : 0;
		if (depth <= 0 || !raw(r, false))
			return;
		s = r->raw.s;
	}
}

/*
 * Arguments of a macro, in place: with quotes around them gone. Tells which had some, if asked.
 */
int
roff_split(char *s, char ***all, bool **quoted)
{
	char *to, **list = NULL;
	int n = 0;
	bool q, *marks = NULL;

	while (*s) {
		while (*s == ' ')
			s++;
		if (!*s)
			break;
		if (n % 16 == 0) {
			if (!(list = realloc(list, sizeof(*list) * (size_t)(n + 17))) ||
			    !(marks = realloc(marks, sizeof(*marks) * (size_t)(n + 17))))
				err(6, NULL);
		}
		q = *s == '"';
		if (q)
			s++;
		marks[n] = q;
		list[n++] = to = s;
		while (*s && (q || *s != ' ')) {
			if (q && *s == '"') {
				if (s[1] != '"')
					break;
				s++;
			} else if (*s == '\\' && s[1]) {
				if (s[1] != '\\')
					*to++ = *s;
				s++;
			}
			*to++ = *s++;
		}
		if (*s)
			s++;
		*to = '\0';
	}
	if (!list)
		list = grab(1, sizeof(*list));
	*all = list;
	if (quoted)
		*quoted = marks;
	else
		free(marks);
	return n;
}

/* Takes the next word off a line. */
static char *
word(char **s)
{
	char *w;

	*s += strspn(*s, " \t");
	w = *s;
	*s += strcspn(*s, " \t");
	if (**s) {
		*(*s)++ = '\0';
		*s += strspn(*s, " \t");
	}
	return w;
}

static bool
condition(struct roff *r, char **at)
{
	char *s = *at, *a, *b;
	const char *p;
	bool not = false, yes = false;
	long v;
	struct esc e;
	uint32_t cp;

	s += strspn(s, " \t");
	if (*s == '!') {
		not = true;
		s++;
	}
	p = s;
	switch (*s) {
	case '\0':
		break;
	case 'n': case 'o':
		yes = true;
		/* FALLTHROUGH */
	case 'e': case 't': case 'v':
		s++;
		break;
	case 'c':
		s++;
		s += strspn(s, " ");
		if (*s == '\\') {
			s += esc_read(s + 1, &e) - s;
			yes = e.kind == E_CHAR;
		} else if (*s) {
			yes = (*s & 0x80) == 0;
			s += rune(s, &cp);
		}
		break;
	case 'd': case 'r':
		p = s++;
		s += strspn(s, " ");
		a = s;
		s += strcspn(s, " \t");
		yes = *p == 'd' ? value(r, a, (size_t)(s - a)) != NULL :
		    reg(r, a, (size_t)(s - a), false) != NULL;
		break;
	default:
		if (calculate(&p, s + strlen(s), 'u', false, &v)) {
			yes = v > 0;
			s += p - s;
			break;
		}
		if (!(a = strchr(s + 1, *s)) || !(b = strchr(a + 1, *s))) {
			s += strcspn(s, " \t");
			break;
		}
		yes = a - s == b - a && !strncmp(s, a, (size_t)(a - s));
		s = b + 1;
	}
	*at = s + strspn(s, " \t");
	return yes != not;
}

/* What's done if a condition holds: the rest of the line, or what's in the braces. */
static bool
branch(struct roff *r, char *s, bool yes, bool loop, struct line *l)
{
	struct source *t = r->top;
	size_t at = t->line_at;

	if (!yes) {
		skip_to(r, s, 0);
		return false;
	}
	if (s[0] == '\\' && s[1] == '{') {
		if (r->depth < DEEP)
			r->braces[r->depth++] = (struct brace){ loop, t, at };
		s += 2;
		s += strspn(s, " \t");
		if (!*s)
			return false;
	} else if (loop) {
		t->at = at;
	}
	return *s && process(r, s, l);
}

/* Closes braces. The loop that one of them ends starts over. */
static void
close_brace(struct roff *r)
{
	struct brace *b;

	if (!r->depth)
		return;
	b = &r->braces[--r->depth];
	if (b->loop)
		b->in->at = b->at;
}

/* Keeps the lines up to .name or .. for a macro, or throws them away. */
static void
collect(struct roff *r, char *s, const char *kind)
{
	struct buf b = { 0 };
	char *name_ = NULL, *last, *end;
	const char *old;
	size_t n;
	bool keep = strcmp(kind, "ig") != 0;

	if (keep) {
		name_ = word(&s);
		if (strlen(kind) > 2 && kind[2] == 'i') {
			old = value(r, name_, strlen(name_));
			name_ = copy(old ? old : "", old ? strlen(old) : 0);
		} else {
			name_ = copy(name_, strlen(name_));
		}
	}
	last = word(&s);
	if (keep && kind[2] == 'i' && (old = value(r, last, strlen(last))))
		last = copy(old, strlen(old));
	else
		last = copy(last, strlen(last));
	if (!*last) {
		free(last);
		last = copy(".", 1);
	}
	if (keep && kind[0] == 'a' && (old = value(r, name_, strlen(name_))))
		adds(&b, old);
	add(&b, "", 0);
	n = strlen(last);
	while (raw(r, true)) {
		if (*r->raw.s == r->control || *r->raw.s == '\'') {
			end = r->raw.s + 1;
			end += strspn(end, " \t");
			if (!strncmp(end, last, n) && (!end[n] || strchr(" \t\\", end[n]))) {
				if (strcmp(last, "."))
					r->pending = copy(r->raw.s, r->raw.n);
				break;
			}
		}
		if (!keep)
			continue;
		if (r->escape)
			expand(r, r->raw.s, &b, true);
		else
			adds(&b, r->raw.s);
		addc(&b, '\n');
	}
	if (keep && *name_)
		define(&r->texts, name_, b.s, b.n);
	free(name_);
	free(last);
	free(b.s);
}

/* One character as it is in a text: itself, or an escape. */
static size_t
one(const char *s)
{
	struct esc e;
	uint32_t cp;

	return *s == '\\' && s[1] ? (size_t)(esc_read(s + 1, &e) - s) : rune(s, &cp);
}

static void
set_instead(struct roff *r, const char *what, size_t n, const char *s, size_t m)
{
	char *k = copy(what, n);

	define(&r->instead, k, s, m);
	free(k);
}

const char *
roff_instead(struct roff *r, const char *s, size_t n)
{
	struct text *t = r && r->instead ? *find(&r->instead, s, n) : NULL;

	return t ? t->s : NULL;
}

static void
string(struct roff *r, char *s, bool more)
{
	struct buf b = { 0 };
	char *k = word(&s);
	const char *old;

	if (!*k)
		return;
	if (more && (old = value(r, k, strlen(k))))
		adds(&b, old);
	if (*s == '"')
		s++;
	add(&b, "", 0);
	for (; *s; s++) {
		if (*s == '\\' && s[1] == '\\')
			s++;
		addc(&b, *s);
	}
	define(&r->texts, k, b.s, b.n);
	free(b.s);
}

static void
set_register(struct roff *r, char *s)
{
	char *k = word(&s);
	const char *p = s;
	struct reg *g;
	long v = 0;
	char sign;

	if (!*k)
		return;
	g = reg(r, k, strlen(k), true);
	sign = *s;
	if (sign == '+' || sign == '-')
		p++;
	if (calculate(&p, s + strlen(s), 'u', false, &v))
		g->value = sign == '+' ? g->value + v : sign == '-' ? g->value - v : v;
	else if (!*s)
		g->value = 0;
	p += strspn(p, " \t");
	if (*p)
		g->step = atol(p);
}

/* Runs a macro of the page. */
static void
run(struct roff *r, const char *body, char *args)
{
	struct source *t;
	int deep = 0;

	for (t = r->top; t; t = t->up)
		deep++;
	if (deep > DEEP)
		return;
	push(r, copy(body, strlen(body)), strlen(body), true);
	r->top->args = copy(args, strlen(args));
	r->top->argc = roff_split(r->top->args, &r->top->argv, NULL);
}

/* Does a request that is done here. Tells if it was one; *back if l has something. */
static bool
request(struct roff *r, const char *k, char *s, struct line *l, bool *back)
{
	char *a, *b;
	const char *old;
	long v;

	*back = false;
	if (!strcmp(k, "if") || !strcmp(k, "ie")) {
		bool yes = condition(r, &s);

		if (k[1] == 'e' && r->else_n < DEEP)
			r->elses[r->else_n++] = !yes;
		*back = branch(r, s, yes, false, l);
	} else if (!strcmp(k, "el")) {
		*back = branch(r, s, r->else_n && r->elses[--r->else_n], false, l);
	} else if (!strcmp(k, "while")) {
		bool yes = condition(r, &s);

		*back = branch(r, s, yes, true, l);
	} else if (!strcmp(k, "break")) {
		int n = 0;

		while (r->depth) {
			n++;
			if (r->braces[--r->depth].loop)
				break;
		}
		if (n)
			skip_to(r, "", n);
	} else if (!strcmp(k, "nop")) {
		*back = *s && process(r, s, l);
	} else if (!strcmp(k, "ds") || !strcmp(k, "ds1")) {
		string(r, s, false);
	} else if (!strcmp(k, "as") || !strcmp(k, "as1")) {
		string(r, s, true);
	} else if (!strcmp(k, "nr")) {
		set_register(r, s);
	} else if (!strcmp(k, "rr")) {
		struct reg *g;

		while (*(a = word(&s)))
			if ((g = reg(r, a, strlen(a), false)))
				*g->name = '\0';
	} else if (!strcmp(k, "rm")) {
		while (*(a = word(&s)))
			forget(&r->texts, a);
	} else if (!strcmp(k, "rn") || !strcmp(k, "als")) {
		a = word(&s);
		b = word(&s);
		if (k[0] == 'a') {	/* new name, then old one */
			char *t = a;

			a = b;
			b = t;
		}
		if (!*a || !*b)
			return true;
		if ((old = value(r, a, strlen(a)))) {
			char *t = copy(old, strlen(old));

			define(&r->texts, b, t, strlen(t));
			free(t);
		} else {
			struct buf call = { 0 };

			addc(&call, '.');
			adds(&call, a);
			adds(&call, " \\$@\n");
			define(&r->texts, b, call.s, call.n);
			free(call.s);
		}
		if (k[0] == 'r')
			forget(&r->texts, a);
	} else if (!strcmp(k, "ec")) {
		r->escape = *s ? *s : '\\';
	} else if (!strcmp(k, "eo")) {
		r->escape = '\0';
	} else if (!strcmp(k, "cc")) {
		r->control = *s ? *s : '.';
	} else if (!strcmp(k, "tr")) {
		while (*s) {
			size_t n = one(s), m = s[n] ? one(s + n) : 0;

			set_instead(r, s, n, m ? s + n : " ", m ? m : 1);
			s += n + m;
		}
	} else if (!strcmp(k, "char")) {
		size_t n = *s ? one(s) : 0;

		a = s + n;
		a += strspn(a, " \t");
		if (*a == '"')
			a++;
		if (n)
			set_instead(r, s, n, a, strlen(a));
	} else if (!strcmp(k, "shift")) {
		struct source *m = macro_now(r);

		v = *s ? atol(s) : 1;
		if (m && v > 0) {
			if (v > m->argc)
				v = m->argc;
			m->argc -= (int)v;
			memmove(m->argv, m->argv + v, sizeof(*m->argv) * (size_t)m->argc);
		}
	} else if (!strcmp(k, "return")) {
		while (r->top && !r->top->macro && r->top->up)
			pop(r);
		if (r->top && r->top->macro)
			r->top->at = r->top->n;
	} else if (!strcmp(k, "it")) {
		a = word(&s);
		b = word(&s);
		free(r->after);
		r->after = *b ? copy(b, strlen(b)) : NULL;
		r->after_lines = atoi(a);
	} else if (!strcmp(k, "so")) {
		size_t n;

		a = word(&s);
		if (*a && *a != '/' && !strstr(a, "../") && !strstr(a, "/..") && r->load &&
		    macro_now(r) == NULL) {
			int deep = 0;

			for (struct source *t = r->top; t; t = t->up)
				deep++;
			if (deep < 8 && (b = r->load(a, &n)))
				push(r, b, n, false);
		}
	} else if (!strncmp(k, "de", 2) || !strncmp(k, "am", 2) || !strcmp(k, "ig")) {
		static const char *const all[] = { "de", "de1", "dei", "dei1", "am", "am1",
		    "ami", "ami1", "ig" };
		size_t i;

		for (i = 0; i < COUNT(all) && strcmp(k, all[i]); i++)
			;
		if (i == COUNT(all))
			return false;
		collect(r, s, k);
	} else {
		return false;
	}
	return true;
}

bool
roff_knows(const char *k)
{
	for (size_t i = 0; i < COUNT(ignored); i++)
		if (!strcmp(k, ignored[i]))
			return true;
	return false;
}

/* One line with everything put in. Tells if that's something for the caller, in l. */
static bool
process(struct roff *r, char *s, struct line *l)
{
	char *k;
	const char *body;
	bool back;

	if (*s != r->control && *s != '\'') {
		l->kind = L_TEXT;
		l->name = NULL;
		l->text = s;
		return true;
	}
	s++;
	s += strspn(s, " \t");
	k = s;
	s += strcspn(s, " \t\\");
	if (s == k)
		return false;
	if (*s == '\\') {
		/* A name can't have one: what comes is the first argument. */
		size_t n = (size_t)(s - k);

		memmove(k - 1, k, n);
		k--;
		k[n] = '\0';
	} else if (*s) {
		*s++ = '\0';
	}
	s += strspn(s, " ");
	if ((body = value(r, k, strlen(k))) && *find(&r->texts, k, strlen(k))) {
		run(r, body, s);
		return false;
	}
	if (!body && *find(&r->texts, k, strlen(k)))
		return false;
	if (request(r, k, s, l, &back))
		return back;
	l->kind = L_MACRO;
	l->name = k;
	l->text = s;
	return true;
}

/* The next line that has something, without blocks. */
static bool
next(struct roff *r, struct line *l)
{
	char *s;
	int closed, own, open, depth;
	bool got;

	for (;;) {
		if (r->pending) {
			r->raw.n = 0;
			adds(&r->raw, r->pending);
			free(r->pending);
			r->pending = NULL;
		} else if (!raw(r, false)) {
			l->kind = L_END;
			return false;
		}
		l->number = r->top ? r->top->number : 0;
		for (struct source *t = r->top; t; t = t->up)
			if (!t->macro)
				l->number = t->number;
		r->done.n = 0;
		add(&r->done, "", 0);
		expand(r, r->raw.s, &r->done, false);
		/* Braces that end here are the line's own, or ones from before. */
		closed = own = open = 0;
		for (s = r->done.s; (s = strchr(s, '\\')) && s[1]; s += 2) {
			if (s[1] == '{') {
				open++;
			} else if (s[1] == '}' && open) {
				open--;
				own++;
			} else if (s[1] == '}') {
				s[1] = '&';
				closed++;
			}
		}
		while (closed--)
			close_brace(r);
		depth = r->depth;
		got = process(r, r->done.s, l);
		while (own-- && r->depth > depth)
			close_brace(r);
		if (got) {
			if (l->kind == L_TEXT && r->after && --r->after_lines <= 0) {
				struct buf b = { 0 };

				addc(&b, '.');
				adds(&b, r->after);
				addc(&b, '\n');
				push(r, b.s, b.n, false);
				free(r->after);
				r->after = NULL;
			}
			return true;
		}
	}
}

/* A table or equation as a whole */
static void
gather(struct roff *r, struct line *l, const char *end, int kind)
{
	struct line in;

	r->block.n = 0;
	add(&r->block, "", 0);
	while (next(r, &in)) {
		if (in.kind == L_MACRO) {
			if (!strcmp(in.name, end))
				break;
			if (!strcmp(in.name, "T&"))
				adds(&r->block, ".T&\n");
			else if (kind == L_TABLE && *in.name >= '0' && *in.name <= '9') {
				/* a number */
				addc(&r->block, '.');
				adds(&r->block, in.name);
				if (*in.text)
					addc(&r->block, '\t');
				adds(&r->block, in.text);
				addc(&r->block, '\n');
			}
			else if (kind == L_TABLE && *in.text && strchr("BIR", *in.name)) {
				adds(&r->block, in.text);
				addc(&r->block, '\n');
			}
			continue;
		}
		adds(&r->block, in.text);
		addc(&r->block, '\n');
	}
	l->kind = kind;
	l->name = NULL;
	l->text = r->block.s;
}

bool
roff_line(struct roff *r, struct line *l)
{
	if (!next(r, l))
		return false;
	if (l->kind == L_MACRO && !strcmp(l->name, "TS"))
		gather(r, l, "TE", L_TABLE);
	else if (l->kind == L_MACRO && !strcmp(l->name, "EQ"))
		gather(r, l, "EN", L_EQUATION);
	return true;
}

struct roff *
roff_open(char *s, size_t n, const char *device, char *(*load)(const char *, size_t *))
{
	struct roff *r = grab(1, sizeof(*r));

	r->device = device;
	r->load = load;
	r->control = '.';
	r->escape = '\\';
	push(r, s, n, false);
	return r;
}

static void
free_texts(struct text *t)
{
	struct text *next_;

	for (; t; t = next_) {
		next_ = t->next;
		free(t->name);
		free(t->s);
		free(t);
	}
}

void
roff_close(struct roff *r)
{
	struct reg *g;

	while (r->top)
		pop(r);
	free_texts(r->texts);
	free_texts(r->instead);
	while ((g = r->regs)) {
		r->regs = g->next;
		free(g->name);
		free(g);
	}
	free(r->raw.s);
	free(r->done.s);
	free(r->block.s);
	free(r->after);
	free(r->pending);
	free(r);
}
