/* SPDX-License-Identifier: 0BSD */
/* Equations as eqn(7) has them, written in a line: there's no room above and below. */
#include <err.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "man.h"

#define DEEP	100
#define LONG	4000

struct defined {
	struct defined *next;
	char *name, *value;
};

struct eq {
	const char *s;
	char *own;		/* s after definitions */
	int expansions;
	struct buf word;
	bool quoted, any;
	int deep;
};

static struct defined *defines;

/* What's shown for a word */
static const struct { const char *is, *shown; } signs[] = {
	{ "alpha", "\\(*a" }, { "beta", "\\(*b" }, { "chi", "\\(*x" }, { "delta", "\\(*d" },
	{ "epsilon", "\\(*e" }, { "eta", "\\(*y" }, { "gamma", "\\(*g" }, { "iota", "\\(*i" },
	{ "kappa", "\\(*k" }, { "lambda", "\\(*l" }, { "mu", "\\(*m" }, { "nu", "\\(*n" },
	{ "omega", "\\(*w" }, { "omicron", "\\(*o" }, { "phi", "\\(*f" }, { "pi", "\\(*p" },
	{ "psi", "\\(*q" }, { "rho", "\\(*r" }, { "sigma", "\\(*s" }, { "tau", "\\(*t" },
	{ "theta", "\\(*h" }, { "upsilon", "\\(*u" }, { "xi", "\\(*c" }, { "zeta", "\\(*z" },
	{ "DELTA", "\\(*D" }, { "GAMMA", "\\(*G" }, { "LAMBDA", "\\(*L" }, { "OMEGA", "\\(*W" },
	{ "PHI", "\\(*F" }, { "PI", "\\(*P" }, { "PSI", "\\(*Q" }, { "SIGMA", "\\(*S" },
	{ "THETA", "\\(*H" }, { "UPSILON", "\\(*U" }, { "XI", "\\(*C" },
	{ "inter", "\\(ca" }, { "union", "\\(cu" }, { "prod", "\\(product" }, { "int", "\\(is" },
	{ "sum", "\\[sum]" }, { "grad", "\\(gr" }, { "del", "\\(gr" }, { "times", "\\(mu" },
	{ "cdot", "\\(pc" }, { "nothing", "\\&" }, { "approx", "\\(~~" }, { "prime", "\\(fm" },
	{ "half", "\\(12" }, { "partial", "\\(pd" }, { "inf", "\\(if" }, { ">>", "\\(>>" },
	{ "<<", "\\(<<" }, { "<-", "\\(<-" }, { "->", "\\(->" }, { "+-", "\\(+-" },
	{ "!=", "\\(!=" }, { "==", "\\(==" }, { "<=", "\\(<=" }, { ">=", "\\(>=" },
	{ "-", "\\(mi" },
};

/* These aren't variables. */
static const char functions[] = " and arc cos cosh det exp for if Im lim ln log max min Re sin "
    "sinh tan tanh arg sec csc cot ";

static const struct { const char *is, *shown; } marks[] = {
	{ "dot", "\\(a." }, { "dotdot", "\\(ad" }, { "hat", "\\(ha" }, { "tilde", "\\(ti" },
	{ "vec", "\\(->" }, { "dyad", "\\(<>" }, { "bar", "\\(rn" }, { "under", "\\(ul" },
};

static void
forget(const char *name)
{
	for (struct defined **d = &defines; *d; d = &(*d)->next)
		if (!strcmp((*d)->name, name)) {
			struct defined *gone = *d;

			*d = gone->next;
			free(gone->name);
			free(gone->value);
			free(gone);
			return;
		}
}

static bool
word_end(char c)
{
	return !c || strchr(" \t\n^~{}\"", c);
}

/* Reads the next word. Definitions are put in its place first. */
static bool
next(struct eq *e, bool expand)
{
	size_t n;

	for (;;) {
		struct defined *d;

		e->s += strspn(e->s, " \t\n^~");
		e->word.n = 0;
		e->quoted = false;
		add(&e->word, "", 0);
		if (!*e->s)
			return e->any = false;
		e->any = true;
		if (*e->s == '"') {
			n = strcspn(++e->s, "\"");
			add(&e->word, e->s, n);
			e->s += n;
			e->s += *e->s == '"';
			e->quoted = true;
			return true;
		}
		if (*e->s == '{' || *e->s == '}') {
			addc(&e->word, *e->s++);
			return true;
		}
		for (n = 0; !word_end(e->s[n]); n++)
			if (e->s[n] == '\\' && e->s[n + 1])
				n++;
		add(&e->word, e->s, n);
		e->s += n;
		if (!expand)
			return true;
		for (d = defines; d && strcmp(d->name, e->word.s); d = d->next)
			;
		if (!d || e->expansions++ > DEEP || strlen(e->s) > LONG)
			return true;
		{
			struct buf b = { 0 };

			adds(&b, d->value);
			addc(&b, ' ');
			adds(&b, e->s);
			free(e->own);
			e->s = e->own = b.s;
		}
	}
}

static bool
is(const struct eq *e, const char *s)
{
	return e->any && !e->quoted && !strcmp(e->word.s, s);
}

/* Parts of a word by kind: names are italic, numbers and signs upright. */
static void
letters(struct buf *b, const char *s, int font)
{
	char pad[64];

	for (size_t i = 0; i < COUNT(signs); i++)
		if (!strcmp(signs[i].is, s)) {
			adds(b, signs[i].shown);
			return;
		}
	snprintf(pad, sizeof(pad), " %.60s ", s);
	if (font < 0 && strlen(s) < 10 && strstr(functions, pad)) {
		adds(b, s);
		return;
	}
	while (*s) {
		size_t n = 0;
		bool name = false;
		struct esc x;

		if (*s == '\\') {
			n = (size_t)(esc_read(s + 1, &x) - s);
		} else if (letter_of(*s)) {
			while (letter_of(s[n]))
				n++;
			name = true;
		} else if (*s == '-') {
			adds(b, "\\(mi");
			s++;
			continue;
		} else {
			while (s[n] && s[n] != '\\' && s[n] != '-' && !letter_of(s[n]))
				n++;
		}
		if (font > 0 || (font < 0 && name)) {
			adds(b, font > 0 && font & BOLD ? "\\fB" : "\\fI");
			add(b, s, n);
			adds(b, "\\fR");
		} else {
			add(b, s, n);
		}
		s += n;
	}
}

static void sequence(struct eq *, struct buf *, int, const char *);

/* A word, something in braces, or a pile; the next word was read already. Tells if it's several. */
static bool
simple(struct eq *e, struct buf *b, int font)
{
	static const char *const fonts[] = { "roman", "italic", "bold", "fat" };
	bool several = false;

	if (!e->any)
		return false;
	if (++e->deep > DEEP) {
		while (next(e, false))
			;
		e->deep--;
		return false;
	}
	for (size_t i = 0; i < COUNT(fonts); i++)
		if (is(e, fonts[i])) {
			next(e, true);
			several = simple(e, b, i == 0 ? ROMAN : i == 1 ? ITALIC : BOLD);
			e->deep--;
			return several;
		}
	if (is(e, "size") || is(e, "font") || is(e, "back") || is(e, "fwd") || is(e, "up") ||
	    is(e, "down")) {
		next(e, true);
		next(e, true);
		several = simple(e, b, font);
	} else if (is(e, "{")) {
		next(e, true);
		addc(b, '(');
		sequence(e, b, font, "}");
		addc(b, ')');
		if (is(e, "}"))
			next(e, true);
	} else if (is(e, "sqrt")) {
		struct buf in = { 0 };

		add(&in, "", 0);
		next(e, true);
		several = simple(e, &in, font);
		adds(b, "\\(sr");
		if (*in.s != '(')
			addc(b, '(');
		adds(b, in.s);
		if (*in.s != '(')
			addc(b, ')');
		free(in.s);
	} else if (is(e, "left")) {
		next(e, true);
		if (is(e, "floor") || is(e, "ceiling"))
			adds(b, is(e, "floor") ? "\\(lf" : "\\(lc");
		else
			adds(b, e->word.s);
		next(e, true);
		sequence(e, b, font, "right");
		if (is(e, "right")) {
			next(e, true);
			if (is(e, "floor") || is(e, "ceiling"))
				adds(b, is(e, "floor") ? "\\(rf" : "\\(rc");
			else
				adds(b, e->word.s);
			next(e, true);
		}
	} else if (is(e, "matrix")) {
		next(e, true);
		if (is(e, "{"))
			next(e, true);
		sequence(e, b, font, "}");
		if (is(e, "}"))
			next(e, true);
	} else if (is(e, "pile") || is(e, "lpile") || is(e, "cpile") || is(e, "rpile") ||
	    is(e, "col") || is(e, "lcol") || is(e, "ccol") || is(e, "rcol")) {
		bool column = e->word.s[e->word.n - 1] == 'l';

		next(e, true);
		if (is(e, "{"))
			next(e, true);
		addc(b, column ? '(' : '{');
		sequence(e, b, font, "}");
		addc(b, column ? ')' : '}');
		if (is(e, "}"))
			next(e, true);
	} else {
		letters(b, e->word.s, font);
		next(e, true);
	}
	for (size_t i = 0; i < COUNT(marks); i++)
		if (is(e, marks[i].is)) {
			adds(b, marks[i].shown);
			next(e, true);
			i = (size_t)-1;
		}
	e->deep--;
	return several;
}

/* One with what's above and below it. Tells if there is some. */
static bool
with_scripts(struct eq *e, struct buf *b, int font)
{
	bool any = simple(e, b, font);

	while (is(e, "sub") || is(e, "sup") || is(e, "from") || is(e, "to")) {
		bool low = is(e, "sub") || is(e, "from");

		addc(b, low ? '_' : '^');
		next(e, true);
		if (e->any && !is(e, "}")) {
			struct buf in = { 0 };
			bool wrap;

			add(&in, "", 0);
			simple(e, &in, font);
			/* Without the height, it has to be seen where these end. */
			wrap = *in.s != '(' && strpbrk(in.s, "=+/<>");
			if (wrap)
				addc(b, '(');
			adds(b, in.s);
			if (wrap)
				addc(b, ')');
			free(in.s);
		}
		any = true;
	}
	return any;
}

static void
sequence(struct eq *e, struct buf *b, int font, const char *until)
{
	bool first = true;

	if (++e->deep > DEEP)
		while (next(e, false))
			;
	while (e->any && !(until && is(e, until))) {
		struct buf one = { 0 }, two = { 0 };
		bool several;

		if (is(e, "above")) {
			adds(b, ",");
			next(e, true);
			continue;
		}
		if (is(e, "mark") || is(e, "lineup") || is(e, "}")) {
			next(e, true);
			continue;
		}
		if (is(e, "define") || is(e, "ndefine") || is(e, "tdefine")) {
			bool keep = !is(e, "tdefine");
			struct defined *d;
			const char *end;
			char name[64];

			next(e, false);
			snprintf(name, sizeof(name), "%s", e->word.s);
			e->s += strspn(e->s, " \t\n");
			if (!*e->s || !(end = strchr(e->s + 1, *e->s))) {
				e->any = false;
				break;
			}
			if (keep && *name) {
				forget(name);
				d = grab(1, sizeof(*d));
				d->name = copy(name, strlen(name));
				d->value = copy(e->s + 1, (size_t)(end - e->s - 1));
				d->next = defines;
				defines = d;
			}
			e->s = end + 1;
			next(e, true);
			continue;
		}
		if (is(e, "undef")) {
			if (next(e, false))
				forget(e->word.s);
			next(e, true);
			continue;
		}
		if (is(e, "gfont") || is(e, "gsize") || is(e, "set")) {
			if (is(e, "set"))
				next(e, false);
			next(e, false);
			next(e, true);
			continue;
		}
		add(&one, "", 0);
		several = with_scripts(e, &one, font);
		while (is(e, "over")) {
			bool more;
			struct buf whole = { 0 };

			two.n = 0;
			add(&two, "", 0);
			next(e, true);
			more = e->any && with_scripts(e, &two, font);
			if (several)
				addc(&whole, '(');
			adds(&whole, one.s);
			adds(&whole, several ? ")/" : "/");
			if (more)
				addc(&whole, '(');
			adds(&whole, two.s);
			if (more)
				addc(&whole, ')');
			free(one.s);
			one = whole;
			several = true;
		}
		if (!first && *one.s && !strchr(",.;:)]", *one.s) && b->n && !strchr("([", b->s[b->n - 1]))
			addc(b, ' ');
		first = false;
		adds(b, one.s);
		free(one.s);
		free(two.s);
	}
	e->deep--;
}

/* Writes one, or puts it into b. */
void
equation(struct out *o, char *s, struct buf *b)
{
	struct eq e = { .s = s };
	struct buf shown = { 0 };

	s += strspn(s, " \t\n");
	if (!strncmp(s, "delim", 5) && word_end(s[5]) && !b) {
		s += 5;
		s += strspn(s, " \t");
		if (!strncmp(s, "off", 3) && word_end(s[3])) {
			o->delims_off = true;
		} else if (!strncmp(s, "on", 2) && word_end(s[2])) {
			o->delims_off = false;
		} else if (*s && s[1]) {
			o->delims[0] = s[0];
			o->delims[1] = s[1];
			s += 2;
			o->delims_off = false;
		}
		s += strcspn(s, "\n");
		e.s = s;
	}
	add(&shown, "", 0);
	next(&e, true);
	sequence(&e, &shown, -1, NULL);
	if (b)
		adds(b, shown.s);
	else if (shown.n)
		o->to->words(o, shown.s);
	free(shown.s);
	free(e.word.s);
	free(e.own);
}

void
equations_end(void)
{
	while (defines)
		forget(defines->name);
}
