/* SPDX-License-Identifier: 0BSD */
/* The language of most of the system's manual pages, as mdoc(7) has it. */
#include <err.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "man.h"

#define INDENT	6

enum section { OTHER, NAME, LIBRARY, SYNOPSIS, SEE_ALSO, AUTHORS };

enum flags { CALL = 1, PARSE = 2, BOTH_WAYS = 3 };

struct doc;
/* One macro: does what it's for with the arguments from i on, and gives the one to go on with. */
struct macro {
	const char *name;
	int flags;
	int (*run)(struct doc *, const struct macro *, int);
	int font;
	const char *open, *shut;
};

/* What's open */
struct block {
	const struct macro *m;
	int number;		/* of the line it's on */
	bool ends;		/* properly */
	struct list *list;
	const char *shut;
	int font, font_before, left, tab, in;
	bool as_is, centred;
};

struct doc {
	unsigned said;		/* how much there was so far */
	struct out *o;
	struct roff *roff;
	struct about *about;
	char *name;		/* the last .Nm */
	char **arg;
	bool *quoted;
	int n, number;
	bool first;		/* nothing of this line was done yet */
	enum section section;
	bool tight, tight_soon;	/* .Sm off */
	bool keeps;		/* .Bk */
	bool pp;		/* a blank line is due, if there comes something */
	bool split, split_said, had_author;
	struct block *block;
	int blocks, block_room;
	int before;		/* what the last thing in the synopsis was */
	int arguments;		/* of .Fo so far, or -1 */
	int head;		/* block of the head that this line is in, or -1 */
	const struct macro *head_of;
	char *es, *en;
	struct buf ref[14];
	bool started, in_ref, sub;
	bool loose;		/* .Ek in the synopsis: lines aren't kept together any more */
	bool any_part, article;	/* the title is part of something: it goes in quotes */
};

static const struct macro *lookup(const char *);
static int part(struct doc *, const struct macro *, int);
static int lk(struct doc *, const struct macro *, int);
static int call(struct doc *, const struct macro *, int);
static void rest(struct doc *, int, int);

/* One printable argument */
static void
say(struct doc *d, const char *s)
{
	char *with = NULL;

	if (d->o->delims[0] && !d->o->delims_off && strchr(s, d->o->delims[0]))
		s = with = with_equations(d->o, s);
	if (d->tight && !d->tight_soon)
		d->o->glue = true;
	d->tight_soon = false;
	d->said++;
	d->o->to->words(d->o, s);
	free(with);
}

static void
say_glued(struct doc *d, const char *s)
{
	d->o->glue = true;
	d->tight_soon = false;
	d->o->to->words(d->o, s);
}

enum { NO_MARK, OPENS, CLOSES, MIDDLE };

static int
mark(struct doc *d, int i)
{
	const char *s = d->arg[i];

	if (*s == '\\' && s[1] == '.' && !s[2])
		return CLOSES;
	if (!strcmp(s, "\\fR|\\fP"))
		return MIDDLE;
	if (!*s || s[1])
		return NO_MARK;
	return strchr("([", *s) ? OPENS : strchr(".,:;)]?!", *s) ? CLOSES :
	    *s == '|' ? MIDDLE : NO_MARK;
}

static void
say_mark(struct doc *d, int i)
{
	switch (mark(d, i)) {
	case CLOSES:
		say_glued(d, d->arg[i]);
		break;
	case OPENS:
		say(d, d->arg[i]);
		d->o->glue = true;
		break;
	default:
		say(d, d->arg[i]);
	}
}

/* The macro that an argument is, if it can be one there */
static const struct macro *
macro_at(struct doc *d, int i)
{
	const struct macro *m;

	if (i >= d->n || d->quoted[i])
		return NULL;
	m = lookup(d->arg[i]);
	return m && (m->flags & CALL) ? m : NULL;
}

static struct list *
list_now(struct doc *d)
{
	for (int i = d->blocks; i-- > 0;)
		if (d->block[i].list)
			return d->block[i].list;
	return NULL;
}

/* In the cells of a list a tab goes to the next one. */
static bool
cells(struct doc *d, char *s)
{
	struct list *l = list_now(d);
	char *tab = strchr(s, '\t');

	if (!tab || !l || l->kind != LIST_COLUMN || !l->open)
		return false;
	while (tab) {
		*tab = '\0';
		if (*s)
			say(d, s);
		d->o->to->list(d->o, l, AT_CELL);
		d->o->font = d->o->font_before = ROMAN;
		s = tab + 1;
		if (!*s)
			d->o->glue = false;
		tab = strchr(s, '\t');
	}
	if (*s)
		say(d, s);
	return true;
}

/* The arguments from i up to end, with the macros among them */
static void
rest(struct doc *d, int i, int end)
{
	const struct macro *m;
	int n = d->n;

	d->n = end;
	while (i < end) {
		if ((m = macro_at(d, i))) {
			i = call(d, m, i + 1);
		} else {
			if (!cells(d, d->arg[i]))
				say_mark(d, i);
			i++;
			d->first = false;
		}
	}
	d->n = n;
}

static int
call(struct doc *d, const struct macro *m, int i)
{
	i = m->run(d, m, i);
	d->first = false;
	return i;
}

/* Changes the font for what comes, and back */
static void
begin(struct doc *d, const struct macro *m, int *font)
{
	struct out *o = d->o;

	font[0] = o->font;
	font[1] = o->font_before;
	if (m->font >= 0) {
		if (d->head_of && d->head_of->name[0] == 'S' && m->font == ITALIC)
			o->font = BOTH;
		else
			o->font = m->font;
		o->font_before = o->font;
	}
	o->to->span(o, m->name, NULL);
}

static void
end(struct doc *d, int *font)
{
	d->o->font = font[0];
	d->o->font_before = font[1];
	d->o->to->span(d->o, NULL, NULL);
}

/* Most macros: words in a font, that marks are not part of */
static int
plain(struct doc *d, const struct macro *m, int i)
{
	bool any = false, open = false;
	int font[2], k;

	if (i < d->n && mark(d, i) == CLOSES && !m->open && strcmp(m->name, "Ns"))
		say(d, d->arg[i++]);
	for (; i < d->n && !macro_at(d, i); i++) {
		k = mark(d, i);
		if (k == CLOSES && !any && m->open) {
			begin(d, m, font);
			say(d, m->open);
			end(d, font);
			any = true;
		}
		if (k) {
			if (open)
				end(d, font);
			open = false;
			say_mark(d, i);
			continue;
		}
		if (!open)
			begin(d, m, font);
		open = any = true;
		if (!cells(d, d->arg[i]))
			say(d, d->arg[i]);
	}
	if (open)
		end(d, font);
	if (!any && m->open) {
		if (i && mark(d, i - 1) == OPENS)
			d->o->glue = false;
		begin(d, m, font);
		say(d, m->open);
		end(d, font);
	}
	return i;
}

static int
flag(struct doc *d, const struct macro *m, int i)
{
	bool any = false;
	int font[2], k;

	for (; i < d->n && !macro_at(d, i); i++) {
		k = mark(d, i);
		if (k == CLOSES && !any) {
			begin(d, m, font);
			say(d, "\\-");
			end(d, font);
			any = true;
		}
		if (k) {
			say_mark(d, i);
			continue;
		}
		any = true;
		begin(d, m, font);
		say(d, "\\-");
		if (*d->arg[i])
			say_glued(d, d->arg[i]);
		end(d, font);
	}
	if (!any) {
		begin(d, m, font);
		say(d, "\\-");
		end(d, font);
		if (i < d->n)
			d->o->glue = true;
	}
	return i;
}

/* Something in brackets or the like until the end of the line */
static int
enclosed(struct doc *d, const struct macro *m, int i)
{
	int last = d->n;
	const char *open = m->open, *shut = m->shut;
	bool glued;

	for (int k = i; k < last; k++)
		if (macro_at(d, k) && !strcmp(d->arg[k], "Ta"))
			last = k;
	while (i < last && mark(d, i) == OPENS)
		say_mark(d, i++);
	while (last > i && mark(d, last - 1) == CLOSES && !d->quoted[last - 1])
		last--;
	d->first = false;
	if (!open) {
		open = d->es ? d->es : "";
		shut = d->en ? d->en : "";
	}
	if (m->name[0] == 'A' && i < last && !strcmp(d->arg[i], "Mt"))
		open = "<", shut = ">";
	d->o->to->span(d->o, m->name, NULL);
	if (*open) {
		say(d, open);
		d->o->glue = true;
	}
	rest(d, i, last);
	glued = d->o->glue && last > i && !strcmp(d->arg[last - 1], "Ns");
	if (*shut)
		say_glued(d, shut);
	d->o->glue = glued;
	d->o->to->span(d->o, NULL, NULL);
	return last;
}

static struct block *
push(struct doc *d, const struct macro *m)
{
	struct block *b;

	if (d->blocks == d->block_room) {
		d->block_room = d->block_room * 2 + 16;
		if (!(d->block = realloc(d->block, sizeof(*b) * (size_t)d->block_room)))
			err(6, NULL);
	}
	b = &d->block[d->blocks++];
	memset(b, 0, sizeof(*b));
	b->m = m;
	b->number = d->number;
	b->font = d->o->font;
	b->font_before = d->o->font_before;
	b->left = d->o->left;
	b->as_is = d->o->as_is;
	b->centred = d->o->centred;
	b->tab = d->o->tab;
	return b;
}

static void
end_head(struct doc *d)
{
	struct list *l = list_now(d);

	d->head = -1;
	if (d->head_of->name[0] == 'S') {
		d->head_of = NULL;
		d->o->to->heading(d->o, 1 + (strcmp(d->block[d->blocks - 1].m->name, "Ss") == 0), false);
		d->blocks--;
		return;
	}
	d->head_of = NULL;
	if (!l)
		return;
	if (l->kind == LIST_DIAG)
		d->o->font = d->o->font_before = ROMAN;
	d->o->to->list(d->o, l, AT_BODY);
	l->said = d->said;
	if (l->kind == LIST_DIAG || l->kind == LIST_INSET) {
		say_glued(d, l->kind == LIST_DIAG ? "\\ \\ " : "\\ ");
		d->o->glue = true;
	}
}

/* Closes block number n, wherever it is. */
static void
shut(struct doc *d, int n)
{
	struct block b = d->block[n];
	struct out *o = d->o;

	memmove(d->block + n, d->block + n + 1, sizeof(b) * (size_t)(d->blocks - n - 1));
	d->blocks--;
	if (d->head > n)
		d->head--;
	if (b.shut) {
		if (*b.shut)
			say_glued(d, b.shut);
	} else if (b.list) {
		struct list *l = b.list;

		if (l->open && l->kind == LIST_COLUMN)
			l->open = false;
		o->to->list(o, l, AT_END);
		free(l->widths);
		free(l);
	} else if (!strcmp(b.m->name, "Bd")) {
		o->to->newline(o);
		o->to->block(o, b.in ? BLOCK_LITERAL : BLOCK_PLAIN, b.left - o->left, false);
		o->as_is = b.as_is;
		o->centred = b.centred;
		o->tab = b.tab;
		o->font = b.font;
		o->font_before = b.font_before;
	} else if (!strcmp(b.m->name, "Nm")) {
		o->to->block(o, BLOCK_NAME, b.left - o->left, false);
	} else if (!strcmp(b.m->name, "Bf")) {
		o->font = b.font;
		o->font_before = b.font_before;
	} else if (!strcmp(b.m->name, "Bk")) {
		d->keeps = o->keep = false;
		d->loose = true;
	}
}

static void
shut_down_to(struct doc *d, int n)
{
	static const char *const need_end[] = { "Bd", "Bf", "Bk", "Bl", "Fo" };

	while (d->blocks > n) {
		struct block *b = &d->block[d->blocks - 1];

		for (size_t i = 0; i < COUNT(need_end); i++)
			if (b->ends)
				break;
			else if (b->shut ? !i : !strcmp(b->m->name, need_end[i]))
				complain(b->number, "the end of this block is missing: %s", b->m->name);
		if (d->head_of && d->head >= d->blocks - 1)
			end_head(d);
		if (d->blocks > n)
			shut(d, d->blocks - 1);
	}
}

/* The innermost block that a macro opened, or -1 */
static int
opened(struct doc *d, const char *name)
{
	for (int i = d->blocks; i-- > 0;)
		if (!strcmp(d->block[i].m->name, name))
			return i;
	return -1;
}

static int
explicit_(struct doc *d, const struct macro *m, int i)
{
	const char *open = m->open, *shut_ = m->shut;

	while (i < d->n && mark(d, i) == OPENS)
		say_mark(d, i++);
	if (m->name[0] == 'A' && i < d->n && !strcmp(d->arg[i], "Mt"))
		open = "<", shut_ = ">";
	push(d, m)->shut = shut_;
	if (*open) {
		say(d, open);
		d->o->glue = true;
	}
	return i;
}

/* For closing ones, "open" is the name of what it closes. */
static int
closing(struct doc *d, const struct macro *m, int i)
{
	int n = opened(d, m->open);

	if (n >= 0)
		shut(d, n);
	else
		complain(d->number, "the end of a block that isn't open: %s", m->name);
	return i;
}

static int
eo(struct doc *d, const struct macro *m, int i)
{
	push(d, m)->shut = "";
	if (i < d->n && !macro_at(d, i))
		say(d, d->arg[i++]);
	d->o->glue = true;
	return i;
}

static int
ec(struct doc *d, const struct macro *m, int i)
{
	int n = opened(d, "Eo");

	(void)m;
	if (n >= 0)
		shut(d, n);
	if (i < d->n && !macro_at(d, i))
		say_glued(d, d->arg[i++]);
	return i;
}

static int
es(struct doc *d, const struct macro *m, int i)
{
	(void)m;
	for (int k = 0; k < 2; k++) {
		char **to = k ? &d->en : &d->es;

		if (i < d->n && !macro_at(d, i)) {
			free(*to);
			*to = copy(d->arg[i], strlen(d->arg[i]));
			i++;
		}
	}
	return i;
}

/* Is this in the synopsis, and on a line of its own? */
static bool
synopsis(struct doc *d)
{
	return roff_register(d->roff, "nS") > 0;
}

enum { S_NONE, S_IN, S_FD, S_FT, S_FN, S_FO, S_VT, S_CD, S_NM };

static bool
synopsis_line(struct doc *d, int kind)
{
	int was = d->before;

	if (!synopsis(d) || !d->first)
		return false;
	if (opened(d, "Nm") >= 0 && kind != S_NM) {
		if (kind == S_CD)
			d->o->to->newline(d->o);
		return false;
	}
	if (was != S_NONE && was != S_CD && was != S_NM &&
	    !(was == S_FT && (kind == S_FN || kind == S_FO)) &&
	    (was != kind || kind == S_FT || kind == S_FN || kind == S_FO))
		d->o->to->space(d->o, 1);
	else
		d->o->to->newline(d->o);
	d->before = kind;
	return true;
}

static int
name(struct doc *d, const struct macro *m, int i)
{
	struct out *o = d->o;
	bool block = false, given;
	int font[2], left = o->left, k;

	k = opened(d, "Nm");
	if (synopsis(d) && d->first) {
		if (k >= 0)
			shut(d, k);
		block = synopsis_line(d, S_NM);
		left = o->left;
		o->to->block(o, BLOCK_NAME, 0, true);
	}
	while (i < d->n && mark(d, i) == OPENS)
		say_mark(d, i++);
	given = i < d->n && !macro_at(d, i) && !mark(d, i);
	if (given && !d->name) {
		struct buf b = { 0 };

		for (k = i; k < d->n && !macro_at(d, k) && !mark(d, k); k++) {
			if (k > i)
				addc(&b, ' ');
			adds(&b, d->arg[k]);
		}
		d->name = b.s;
	}
	if (block) {
		const char *s = given ? d->arg[i] : d->name ? d->name : "";

		d->loose = false;
		push(d, m)->left = left;
		begin(d, m, font);
		if (*s)
			say(d, s);
		for (i += given; i < d->n && !macro_at(d, i) && !mark(d, i); i++)
			say(d, d->arg[i]);
		end(d, font);
		o->to->block(o, BLOCK_NAME, columns(s) + 1, true);
		return i;
	}
	if (given || !d->name)
		return plain(d, m, i);
	{
		struct macro me = *m;

		me.open = d->name;
		return plain(d, &me, i);
	}
}

/* The arguments of a function, one by one */
static void
argument(struct doc *d, const char *s)
{
	static const struct macro m = { .name = "Fa", .font = ITALIC };
	int font[2];
	bool keep = d->o->keep;

	if (d->arguments > 0)
		say_glued(d, ",");
	else
		d->o->glue = true;
	d->arguments++;
	begin(d, &m, font);
	if ((synopsis(d) || opened(d, "Fo") >= 0) && !keep) {
		d->o->keep_soon = true;
		say(d, s);
		d->o->keep = false;
	} else {
		say(d, s);
	}
	end(d, font);
}

static void
function_name(struct doc *d, const char *s)
{
	static const struct macro f = { .name = "Fn", .font = BOLD };
	int font[2];

	begin(d, &f, font);
	say(d, s);
	end(d, font);
	say_glued(d, "(");
	d->o->glue = true;
}

static void
hang(struct doc *d, int *left)
{
	struct out *o = d->o;

	*left = o->left;
	if (synopsis(d) && opened(d, "Nm") < 0) {
		if (o->once < 0)
			o->once = o->left;
		o->to->block(o, BLOCK_HANG, 4, true);
	}
}

static void
end_function(struct doc *d, int left)
{
	struct out *o = d->o;

	say_glued(d, ")");
	if (synopsis(d)) {
		say_glued(d, ";");
		o->to->newline(o);
	}
	if (left != o->left)
		o->to->block(o, BLOCK_HANG, left - o->left, false);
}

static int
function(struct doc *d, const struct macro *m, int i)
{
	int left, before = d->arguments;

	(void)m;
	synopsis_line(d, S_FN);
	while (i < d->n && mark(d, i) == OPENS)
		say_mark(d, i++);
	if (i >= d->n || macro_at(d, i))
		return i;
	hang(d, &left);
	function_name(d, d->arg[i++]);
	d->arguments = 0;
	for (; i < d->n && !macro_at(d, i) && !mark(d, i); i++)
		argument(d, d->arg[i]);
	end_function(d, left);
	d->arguments = before;
	return i;
}

static int
fo(struct doc *d, const struct macro *m, int i)
{
	struct block *b;
	int left;

	synopsis_line(d, S_FO);
	hang(d, &left);
	b = push(d, m);
	b->left = left;
	b->shut = "";
	b->in = d->arguments;
	function_name(d, i < d->n ? d->arg[i] : "");
	d->arguments = 0;
	return d->n;
}

static int
fc(struct doc *d, const struct macro *m, int i)
{
	int n = opened(d, "Fo");

	(void)m;
	if (n < 0)
		return i;
	d->arguments = d->block[n].in;
	end_function(d, d->block[n].left);
	shut(d, n);
	return i;
}

static int
fa(struct doc *d, const struct macro *m, int i)
{
	if (d->arguments < 0)
		return plain(d, m, i);
	for (; i < d->n && !macro_at(d, i) && !mark(d, i); i++)
		argument(d, d->arg[i]);
	return i;
}

static int
ft(struct doc *d, const struct macro *m, int i)
{
	synopsis_line(d, m->name[0] == 'V' ? S_VT : S_FT);
	return plain(d, m, i);
}

static int
cd(struct doc *d, const struct macro *m, int i)
{
	synopsis_line(d, S_CD);
	return plain(d, m, i);
}

static int
fd(struct doc *d, const struct macro *m, int i)
{
	int font[2];

	synopsis_line(d, S_FD);
	begin(d, m, font);
	for (; i < d->n; i++)
		say(d, d->arg[i]);
	end(d, font);
	d->o->to->newline(d->o);
	return i;
}

static int
include(struct doc *d, const struct macro *m, int i)
{
	static const struct macro file = { .name = "In", .font = ITALIC };
	bool line = synopsis(d) && d->first;
	int font[2];

	synopsis_line(d, S_IN);
	while (i < d->n && mark(d, i) == OPENS)
		say_mark(d, i++);
	if (i >= d->n || macro_at(d, i))
		return i;
	if (line) {
		begin(d, m, font);
		say(d, "#include");
		say(d, "<");
		say_glued(d, d->arg[i]);
		say_glued(d, ">");
		end(d, font);
	} else {
		say(d, "<");
		d->o->glue = true;
		begin(d, &file, font);
		say(d, d->arg[i]);
		end(d, font);
		say_glued(d, ">");
	}
	return i + 1;
}

static int
ns(struct doc *d, const struct macro *m, int i)
{
	if (!d->first)
		d->o->glue = true;
	return i < d->n && !macro_at(d, i) ? plain(d, m, i) : i;
}

static int
pf(struct doc *d, const struct macro *m, int i)
{
	(void)m;
	if (i < d->n) {
		say(d, d->arg[i++]);
		if (i < d->n)
			d->o->glue = true;
	}
	return i;
}

static int
ap(struct doc *d, const struct macro *m, int i)
{
	(void)m;
	say_glued(d, "\\(aq");
	d->o->glue = true;
	return i;
}

static int
sm(struct doc *d, const struct macro *m, int i)
{
	(void)m;
	if (i >= d->n || (strcmp(d->arg[i], "on") && strcmp(d->arg[i], "off"))) {
		d->tight_soon = d->tight = !d->tight;
		return i;
	}
	d->tight_soon = !d->tight && d->arg[i][1] == 'f';
	d->tight = d->arg[i][1] == 'f';
	return i + 1;
}

static int
xr(struct doc *d, const struct macro *m, int i)
{
	struct buf to = { 0 };
	const char *tab = NULL;
	int font[2];

	while (i < d->n && mark(d, i) == OPENS)
		say_mark(d, i++);
	if (i >= d->n || macro_at(d, i))
		return i;
	adds(&to, d->arg[i]);
	if (i + 1 < d->n && !macro_at(d, i + 1) && !mark(d, i + 1)) {
		adds(&to, "(");
		/* Columns are told apart by tabs here too. */
		tab = strchr(d->arg[i + 1], '\t');
		add(&to, d->arg[i + 1], tab ? (size_t)(tab - d->arg[i + 1]) : strlen(d->arg[i + 1]));
		adds(&to, ")");
		i++;
	}
	(void)m;
	font[0] = d->o->font;
	font[1] = d->o->font_before;
	d->o->to->span(d->o, "Xr", to.s);
	say(d, to.s);
	end(d, font);
	free(to.s);
	if (tab)
		say_glued(d, tab);
	return i + 1;
}

static int
lk(struct doc *d, const struct macro *m, int i)
{
	int last = d->n, uri, font[2] = { d->o->font, d->o->font_before };

	if (i >= d->n || macro_at(d, i))
		return i;
	uri = i++;
	while (last > i && mark(d, last - 1) == CLOSES)
		last--;
	d->o->to->span(d->o, m->name, d->arg[uri]);
	if (i < last) {
		d->o->font = d->o->font_before = ITALIC;
		for (; i < last; i++)
			say(d, d->arg[i]);
		d->o->font = font[0];
		d->o->font_before = font[1];
		say_glued(d, ":");
	}
	say(d, d->arg[uri]);
	end(d, font);
	return last;
}

static int
mt(struct doc *d, const struct macro *m, int i)
{
	struct buf to = { 0 };
	int font[2];

	for (; i < d->n && !macro_at(d, i); i++) {
		if (mark(d, i)) {
			say_mark(d, i);
			continue;
		}
		to.n = 0;
		adds(&to, "mailto:");
		adds(&to, d->arg[i]);
		begin(d, m, font);
		d->o->to->span(d->o, NULL, NULL);
		d->o->to->span(d->o, m->name, to.s);
		say(d, d->arg[i]);
		end(d, font);
	}
	free(to.s);
	return i;
}

static int
lb(struct doc *d, const struct macro *m, int i)
{
	struct buf b = { 0 };
	const char *s;

	(void)m;
	if (i >= d->n)
		return i;
	if (d->section == LIBRARY && d->first)
		d->o->to->newline(d->o);
	if (synopsis(d) && !strncmp(d->arg[i], "lib", 3)) {
		adds(&b, "/* \\-l");
		adds(&b, d->arg[i] + 3);
		adds(&b, " */");
	} else if ((s = name_of_library(d->arg[i]))) {
		adds(&b, s);
		adds(&b, " (");
		adds(&b, d->arg[i]);
		adds(&b, ", \\-l");
		adds(&b, d->arg[i] + 3);
		adds(&b, ")");
	} else {
		adds(&b, "library \\(lq");
		adds(&b, d->arg[i]);
		adds(&b, "\\(rq");
	}
	say(d, b.s);
	free(b.s);
	for (i++; i < d->n; i++)
		say_mark(d, i);
	return i;
}

static int
st(struct doc *d, const struct macro *m, int i)
{
	const char *s;

	(void)m;
	if (i < d->n && *d->arg[i] == '-') {
		if ((s = name_of_standard(d->arg[i] + 1)))
			say(d, s);
		i++;
	}
	return i;
}

static int
at(struct doc *d, const struct macro *m, int i)
{
	static const struct { const char *is, *text; } all[] = {
		{ "v1", "Version\\ 1 AT&T UNIX" }, { "v2", "Version\\ 2 AT&T UNIX" },
		{ "v3", "Version\\ 3 AT&T UNIX" }, { "v4", "Version\\ 4 AT&T UNIX" },
		{ "v5", "Version\\ 5 AT&T UNIX" }, { "v6", "Version\\ 6 AT&T UNIX" },
		{ "v7", "Version\\ 7 AT&T UNIX" }, { "32v", "Version\\ 7 AT&T UNIX/32V" },
		{ "III", "AT&T System\\ III UNIX" }, { "V", "AT&T System\\ V UNIX" },
		{ "V.1", "AT&T System\\ V Release\\ 1 UNIX" },
		{ "V.2", "AT&T System\\ V Release\\ 2 UNIX" },
		{ "V.3", "AT&T System\\ V Release\\ 3 UNIX" },
		{ "V.4", "AT&T System\\ V Release\\ 4 UNIX" },
	};

	(void)m;
	if (i < d->n && !macro_at(d, i) && !mark(d, i)) {
		for (size_t k = 0; k < COUNT(all); k++)
			if (!strcmp(d->arg[i], all[k].is)) {
				say(d, all[k].text);
				return i + 1;
			}
		say(d, "AT&T UNIX");
		say(d, d->arg[i]);
		return i + 1;
	}
	say(d, "AT&T UNIX");
	return i;
}

static int
bx(struct doc *d, const struct macro *m, int i)
{
	struct buf b = { 0 };

	(void)m;
	if (i >= d->n || macro_at(d, i) || mark(d, i)) {
		say(d, "BSD");
		return i;
	}
	adds(&b, d->arg[i++]);
	adds(&b, "BSD");
	if (i < d->n && !macro_at(d, i) && !mark(d, i)) {
		char *s = d->arg[i++];

		addc(&b, '-');
		addc(&b, *s >= 'a' && *s <= 'z' ? *s - 32 : *s);
		if (*s)
			adds(&b, s + 1);
	}
	say(d, b.s);
	free(b.s);
	return i;
}

/* The names of systems, and sentences that are always the same */
static int
fixed(struct doc *d, const struct macro *m, int i)
{
	bool keep = d->o->keep;

	if (!keep)
		d->o->keep_soon = true;
	say(d, m->open);
	if (m->flags && i < d->n && !macro_at(d, i) && !mark(d, i)) {
		char *s = d->arg[i++], *last = s + strlen(s) - 1;

		/* NetBSD 0.9a was 0.9A. */
		if (m->font && *s == '0' && *last >= 'a' && *last <= 'z')
			*last -= 'a' - 'A';
		say(d, s);
	}
	d->o->keep = keep;
	if (!m->flags)
		d->o->sentence = true;
	return i;
}

/* .Ex and .Rv: the names given, or the page's */
static void
names(struct doc *d, int i, int font, const char *after)
{
	struct macro m = { .name = font == BOLD && *after ? "Fn" : "Nm", .font = font };
	int count = d->n - i, f[2];

	for (int k = 0; k < (count > 0 ? count : 1); k++) {
		const char *s = count > 0 ? d->arg[i + k] : d->name ? d->name : "";

		if (k && count > 2)
			say_glued(d, ",");
		if (k && k == count - 1)
			say(d, "and");
		begin(d, &m, f);
		say(d, s);
		end(d, f);
		if (*after)
			say_glued(d, after);
	}
}

static int
ex(struct doc *d, const struct macro *m, int i)
{
	(void)m;
	if (i < d->n && !strcmp(d->arg[i], "-std"))
		i++;
	d->o->to->newline(d->o);
	say(d, "The");
	names(d, i, BOLD, "");
	say(d, d->n - i > 1 ? "utilities exit\\ 0" : "utility exits\\ 0");
	say(d, "on success, and\\ >0 if an error occurs.");
	d->o->sentence = true;
	return d->n;
}

static int
rv(struct doc *d, const struct macro *m, int i)
{
	static const struct macro e = { .name = "Va", .font = ITALIC };
	int font[2];

	(void)m;
	if (i < d->n && !strcmp(d->arg[i], "-std"))
		i++;
	d->o->to->newline(d->o);
	if (i < d->n) {
		say(d, "The");
		names(d, i, BOLD, "()");
		say(d, d->n - i > 1 ? "functions return" : "function returns");
		say(d, "the value\\ 0 if successful;");
	} else {
		say(d, "Upon successful completion, the value\\ 0 is returned;");
	}
	say(d, "otherwise the value\\ \\-1 is returned and the global variable");
	begin(d, &e, font);
	say(d, "errno");
	end(d, font);
	say(d, "is set to indicate the error.");
	d->o->sentence = true;
	return d->n;
}

static int
an(struct doc *d, const struct macro *m, int i)
{
	if (i < d->n && !strcmp(d->arg[i], "-split")) {
		d->split = d->split_said = true;
		d->had_author = false;
		return d->n;
	}
	if (i < d->n && !strcmp(d->arg[i], "-nosplit")) {
		d->split = false;
		d->split_said = true;
		return d->n;
	}
	if (d->split || (!d->split_said && d->section == AUTHORS && d->had_author))
		d->o->to->newline(d->o);
	d->had_author = true;
	return plain(d, m, i);
}

static int
fixed_width(const char *s)
{
	static const struct { const char *names; int n; } all[] = {
		{ " Ds Ms Sy %A indent ", 6 }, { " Cm Do Em Fl Ic Nm Oo Tn Xr ", 10 },
		{ " Ad An Ao Aq Ar Bo Bq Cd Dq Dv Eo Fa No Pf Po Pq Qo So Sq Va Vt ", 12 },
		{ " Op ", 14 }, { " Ev ", 15 }, { " Fn Fo Li Ql Sx ", 16 }, { " Er ", 17 },
		{ " Pa ", 32 },
	};
	char name_[16];
	long v;
	size_t n = strlen(s);
	const char *all_of = s;

	if (n && n < 8) {
		snprintf(name_, sizeof(name_), " %s ", s);
		for (size_t i = 0; i < COUNT(all); i++)
			if (strstr(all[i].names, name_))
				return all[i].n;
		if (n <= 2 && lookup(s))
			return 0;
	}
	if (n > 1 && strchr("icPpfvmnuM", s[n - 1]) &&
	    strspn(s, "0123456789.+-") == n - 1 && roff_length(s, (int)n, 'n', &v))
		return (int)((v + (v < 0 ? -PER_COLUMN : PER_COLUMN) / 2) / PER_COLUMN);
	if (*s == '.' && s[1] && (s = strchr(all_of = s, ' ')))
		return columns(s + strspn(s, " "));
	return columns(all_of);
}

/* A blank line, unless this is right below a heading */
static void
blank_line(struct doc *d)
{
	d->pp = false;
	if (!d->o->fresh)
		d->o->to->space(d->o, 1);
}

static void
due(struct doc *d)
{
	if (d->pp)
		blank_line(d);
}

static int
bd(struct doc *d, const struct macro *m, int i)
{
	struct out *o = d->o;
	bool compact = false, literal = false, centred = false;
	int offset = 0, tab = o->tab;
	struct block *b;

	for (; i < d->n; i++) {
		const char *s = d->arg[i];

		if (!strcmp(s, "-compact"))
			compact = true;
		else if (!strcmp(s, "-literal") || !strcmp(s, "-unfilled"))
			literal = true, tab = s[1] == 'l' ? 8 : tab;
		else if (!strcmp(s, "-centered"))
			centred = true;
		else if (!strcmp(s, "-offset") && i + 1 < d->n)
			offset = !strcmp(d->arg[++i], "left") ? 0 :
			    !strcmp(d->arg[i], "indent-two") ? 2 * INDENT : fixed_width(d->arg[i]);
	}
	if (compact)
		due(d);
	else
		blank_line(d);
	o->to->newline(o);
	b = push(d, m);
	b->in = literal;
	o->to->block(o, literal ? BLOCK_LITERAL : centred ? BLOCK_CENTRED : BLOCK_PLAIN, offset,
	    true);
	o->as_is = literal || centred;
	o->centred = centred;
	o->tab = tab;
	return d->n;
}

static int
ending(struct doc *d, const struct macro *m, int i)
{
	int n = opened(d, m->open);

	(void)i;
	if (n >= 0) {
		d->block[n].ends = true;
		shut_down_to(d, n);
		d->before = S_NONE;
	} else {
		complain(d->number, "the end of a block that isn't open: %s", m->name);
	}
	return d->n;
}

static int
bf(struct doc *d, const struct macro *m, int i)
{
	const char *s = i < d->n ? d->arg[i] : "";
	int font = !strcmp(s, "-emphasis") || !strcmp(s, "Em") ? ITALIC :
	    !strcmp(s, "-symbolic") || !strcmp(s, "Sy") ? BOLD :
	    !strcmp(s, "-literal") || !strcmp(s, "Li") ? ROMAN : -1;

	push(d, m);
	if (font >= 0)
		d->o->font = d->o->font_before = font;
	return d->n;
}

static int
bk(struct doc *d, const struct macro *m, int i)
{
	(void)i;
	push(d, m);
	d->keeps = true;
	return d->n;
}

static int
bl(struct doc *d, const struct macro *m, int i)
{
	static const struct { const char *name; int kind, width; const char *mark; } all[] = {
		{ "-tag", LIST_TAG, 6, NULL }, { "-hang", LIST_HANG, 6, NULL },
		{ "-ohang", LIST_OHANG, 0, NULL }, { "-inset", LIST_INSET, 0, NULL },
		{ "-diag", LIST_DIAG, 0, NULL }, { "-item", LIST_ITEM, 0, NULL },
		{ "-bullet", LIST_MARK, 2, "\\(bu" }, { "-dash", LIST_MARK, 2, "\\-" },
		{ "-hyphen", LIST_MARK, 2, "\\-" }, { "-enum", LIST_NUMBER, 3, NULL },
		{ "-column", LIST_COLUMN, 0, NULL },
	};
	struct list *l = grab(1, sizeof(*l));
	int width = -1;
	bool typed = false;
	size_t k;

	l->kind = LIST_ITEM;
	l->widths = grab((size_t)d->n + 1, sizeof(*l->widths));
	for (; i < d->n; i++) {
		const char *s = d->arg[i];

		for (k = 0; k < COUNT(all) && strcmp(s, all[k].name); k++)
			;
		if (k < COUNT(all) && typed && all[k].kind != LIST_COLUMN) {
			continue;
		} else if (k < COUNT(all)) {
			typed = true;
			l->kind = all[k].kind;
			l->width = all[k].width;
			l->mark = all[k].mark;
		} else if (!strcmp(s, "-compact")) {
			l->compact = true;
		} else if (!strcmp(s, "-offset") && i + 1 < d->n) {
			l->offset = fixed_width(d->arg[++i]);
		} else if (!strcmp(s, "-width") && i + 1 < d->n) {
			width = fixed_width(d->arg[++i]);
		} else if (!strcmp(s, "-width")) {
			width = 0;
		} else if (l->kind != LIST_COLUMN) {
			break;
		} else {
			l->widths[l->columns++] = columns(s);
		}
	}
	if (width >= 0 && l->width)
		l->width = width;
	if (l->width || (width == 0 && l->kind != LIST_OHANG && l->kind != LIST_INSET &&
	    l->kind != LIST_DIAG && l->kind != LIST_ITEM && l->kind != LIST_COLUMN))
		l->width += 2;
	l->least = l->kind == LIST_TAG || l->kind == LIST_HANG ? 2 : 1;
	for (int c = 0; c < l->columns; c++)
		l->widths[c] += l->columns < 5 ? 4 : l->columns == 5 ? 3 : 1;
	if (l->compact)
		due(d);
	d->pp = false;
	if (!l->compact && l->kind == LIST_COLUMN)
		blank_line(d);
	push(d, m)->list = l;
	d->o->to->list(d->o, l, AT_START);
	return d->n;
}

static int
it(struct doc *d, const struct macro *m, int i)
{
	struct out *o = d->o;
	struct list *l;
	int n = d->blocks;

	while (n && !d->block[n - 1].list)
		n--;
	if (!n)
		return d->n;
	shut_down_to(d, n);
	l = d->block[n - 1].list;
	if (l->kind == LIST_COLUMN) {
		due(d);
		o->to->list(o, l, AT_ITEM);
		l->open = true;
		o->to->list(o, l, AT_CELL);
		return i;
	}
	/* Diagnostic messages without a text belong to the next one's. */
	if (l->kind == LIST_DIAG && l->items && l->said == d->said && !d->pp && !l->compact)
		o->to->newline(o);
	else if (!l->compact)
		blank_line(d);
	else
		due(d);
	o->font = o->font_before = l->kind == LIST_DIAG ? BOLD : ROMAN;
	o->to->list(o, l, AT_ITEM);
	d->head = d->blocks;
	d->head_of = m;
	if (l->kind == LIST_MARK || l->kind == LIST_NUMBER || l->kind == LIST_ITEM) {
		end_head(d);
		return d->n;
	}
	if (l->kind == LIST_DIAG) {
		for (; i < d->n; i++)
			say(d, d->arg[i]);
		return i;
	}
	return i;
}

static int
ta(struct doc *d, const struct macro *m, int i)
{
	struct list *l = list_now(d);

	(void)m;
	if (l && l->kind == LIST_COLUMN)
		d->o->to->list(d->o, l, AT_CELL);
	return i;
}

static int
display(struct doc *d, const struct macro *m, int i)
{
	struct out *o = d->o;

	o->to->newline(o);
	o->to->block(o, m->name[1] == 'l' ? BLOCK_LITERAL : BLOCK_PLAIN, INDENT, true);
	rest(d, i, d->n);
	o->to->newline(o);
	o->to->block(o, m->name[1] == 'l' ? BLOCK_LITERAL : BLOCK_PLAIN, -INDENT, false);
	return d->n;
}

static int
pp(struct doc *d, const struct macro *m, int i)
{
	(void)m;
	(void)i;
	d->pp = true;
	return d->n;
}

static int
sh(struct doc *d, const struct macro *m, int i)
{
	static const struct { const char *title; enum section s; } all[] = {
		{ "NAME", NAME }, { "LIBRARY", LIBRARY }, { "SYNOPSIS", SYNOPSIS },
		{ "SEE ALSO", SEE_ALSO }, { "AUTHORS", AUTHORS },
	};
	struct buf b = { 0 };

	shut_down_to(d, 0);
	d->pp = false;
	d->before = S_NONE;
	d->split = d->split_said = d->had_author = false;
	if (m->name[1] == 'h') {
		add(&b, "", 0);
		for (int k = i; k < d->n; k++) {
			if (k > i)
				addc(&b, ' ');
			adds(&b, d->arg[k]);
		}
		d->section = OTHER;
		for (size_t k = 0; k < COUNT(all); k++)
			if (!strcmp(b.s, all[k].title))
				d->section = all[k].s;
		free(b.s);
		roff_set(d->roff, "nS", d->section == SYNOPSIS);
	}
	/* Sections can begin with another, but have a blank line between them. */
	if (d->sub)
		d->o->fresh = false;
	d->sub = m->name[1] == 's';
	d->o->to->heading(d->o, m->name[1] == 'h' ? 1 : 2, true);
	push(d, m);
	d->head = d->blocks;
	d->head_of = m;
	return i;
}

static int
nd(struct doc *d, const struct macro *m, int i)
{
	(void)m;
	d->o->hyphens = true;
	say(d, "\\(en");
	d->o->to->span(d->o, m->name, NULL);
	rest(d, i, d->n);
	d->o->to->span(d->o, NULL, NULL);
	d->o->hyphens = false;
	return d->n;
}

/* What a reference has, in the order in which it's shown */
static const char parts[] = "ATBIJRNVUPQCDO";

static int
rs(struct doc *d, const struct macro *m, int i)
{
	(void)m;
	(void)i;
	due(d);
	if (d->section == SEE_ALSO && !(list_now(d) && list_now(d)->said == d->said))
		blank_line(d);
	d->in_ref = true;
	d->any_part = d->article = false;
	for (size_t k = 0; k < COUNT(d->ref); k++)
		d->ref[k].n = 0;
	return d->n;
}

static int
re(struct doc *d, const struct macro *m, int i)
{
	struct macro part = { 0 };
	char name_[3] = "%", *s, *next;
	bool any = false, article = d->article;
	int font[2];

	(void)m;
	(void)i;
	if (!d->in_ref)
		return d->n;
	d->in_ref = false;
	for (size_t k = 0; k < COUNT(d->ref); k++) {
		int count = 0, total = 0;

		if (!d->ref[k].n)
			continue;
		for (s = d->ref[k].s; *s; s++)
			total += *s == '\n';
		name_[1] = parts[k];
		part.name = name_;
		part.font = parts[k] == 'T' ? (article ? -1 : ITALIC) :
		    strchr("BIJ", parts[k]) ? ITALIC : -1;
		for (s = d->ref[k].s; *s; s = next) {
			next = strchr(s, '\n');
			*next++ = '\0';
			count++;
			if (count > 1 && parts[k] == 'A') {
				if (total > 2)
					say_glued(d, ",");
				if (count == total)
					say(d, "and");
			} else if (any) {
				say_glued(d, ",");
			}
			any = true;
			if (parts[k] == 'T' && article) {
				say(d, "\\(lq");
				d->o->glue = true;
			}
			begin(d, &part, font);
			if (parts[k] == 'U') {
				d->o->to->span(d->o, NULL, NULL);
				d->o->to->span(d->o, "%U", s);
			}
			d->o->hyphens = parts[k] != 'U';
			say(d, s);
			d->o->hyphens = false;
			end(d, font);
			if (parts[k] == 'T' && article)
				say_glued(d, "\\(rq");
		}
	}
	if (any) {
		say_glued(d, ".");
		d->o->sentence = true;
	}
	return d->n;
}

static int
part(struct doc *d, const struct macro *m, int i)
{
	const char *at_;

	if (!d->in_ref || !(at_ = strchr(parts, m->name[1]))) {
		int font[2];

		begin(d, m, font);
		for (; i < d->n; i++)
			say_mark(d, i);
		end(d, font);
		return d->n;
	}
	if (d->any_part && strchr("BJ", m->name[1]))
		d->article = true;
	d->any_part = true;
	for (int k = i; k < d->n; k++) {
		if (k > i && mark(d, k) != CLOSES)
			addc(&d->ref[at_ - parts], ' ');
		adds(&d->ref[at_ - parts], d->arg[k]);
	}
	addc(&d->ref[at_ - parts], '\n');
	return d->n;
}

static int
nothing(struct doc *d, const struct macro *m, int i)
{
	(void)m;
	(void)i;
	return d->n;
}

#define R	ROMAN
#define B	BOLD
#define I	ITALIC
#define SAME	(-1)
#define ENCLOSURE(one, two, three, open, shut) \
	{ one, BOTH_WAYS, enclosed, SAME, open, shut }, \
	{ two, BOTH_WAYS, explicit_, SAME, open, shut }, \
	{ three, BOTH_WAYS, closing, SAME, two, NULL }

static const struct macro macros[] = {
	{ "Dd", 0, nothing, 0, NULL, NULL }, { "Dt", 0, nothing, 0, NULL, NULL },
	{ "Os", 0, nothing, 0, NULL, NULL },
	{ "Sh", PARSE, sh, 0, NULL, NULL }, { "Ss", PARSE, sh, 0, NULL, NULL },
	{ "Pp", 0, pp, 0, NULL, NULL }, { "Lp", 0, pp, 0, NULL, NULL },
	{ "D1", PARSE, display, 0, NULL, NULL }, { "Dl", PARSE, display, 0, NULL, NULL },
	{ "Bd", 0, bd, 0, NULL, NULL }, { "Ed", 0, ending, 0, "Bd", NULL },
	{ "Bl", 0, bl, 0, NULL, NULL }, { "El", 0, ending, 0, "Bl", NULL },
	{ "It", PARSE, it, 0, NULL, NULL }, { "Ta", BOTH_WAYS, ta, 0, NULL, NULL },
	{ "Nm", BOTH_WAYS, name, B, NULL, NULL }, { "Nd", 0, nd, 0, NULL, NULL },
	{ "Fl", BOTH_WAYS, flag, B, NULL, NULL }, { "Ar", BOTH_WAYS, plain, I, "file ...", NULL },
	{ "Ad", BOTH_WAYS, plain, I, NULL, NULL }, { "An", BOTH_WAYS, an, SAME, NULL, NULL },
	{ "Cd", BOTH_WAYS, cd, B, NULL, NULL }, { "Cm", BOTH_WAYS, plain, B, NULL, NULL },
	{ "Dv", BOTH_WAYS, plain, R, NULL, NULL }, { "Em", BOTH_WAYS, plain, I, NULL, NULL },
	{ "Er", BOTH_WAYS, plain, SAME, NULL, NULL }, { "Ev", BOTH_WAYS, plain, SAME, NULL, NULL },
	{ "Ex", 0, ex, 0, NULL, NULL }, { "Rv", 0, rv, 0, NULL, NULL },
	{ "Fa", BOTH_WAYS, fa, I, NULL, NULL }, { "Fd", 0, fd, B, NULL, NULL },
	{ "Fn", BOTH_WAYS, function, 0, NULL, NULL }, { "Fo", 0, fo, 0, NULL, NULL },
	{ "Fc", BOTH_WAYS, fc, 0, NULL, NULL }, { "Ft", BOTH_WAYS, ft, I, NULL, NULL },
	{ "Ot", BOTH_WAYS, ft, I, NULL, NULL }, { "Vt", BOTH_WAYS, ft, I, NULL, NULL },
	{ "Ic", BOTH_WAYS, plain, B, NULL, NULL }, { "In", BOTH_WAYS, include, B, NULL, NULL },
	{ "Li", BOTH_WAYS, plain, R, NULL, NULL }, { "Lk", BOTH_WAYS, lk, 0, NULL, NULL },
	{ "Lb", 0, lb, 0, NULL, NULL }, { "Ms", BOTH_WAYS, plain, B, NULL, NULL },
	{ "Mt", BOTH_WAYS, mt, I, NULL, NULL }, { "No", BOTH_WAYS, plain, R, NULL, NULL },
	{ "Ns", BOTH_WAYS, ns, R, NULL, NULL }, { "Ap", BOTH_WAYS, ap, 0, NULL, NULL },
	{ "Pf", BOTH_WAYS, pf, 0, NULL, NULL }, { "Sm", PARSE, sm, 0, NULL, NULL },
	{ "Pa", BOTH_WAYS, plain, I, "~", NULL }, { "St", BOTH_WAYS, st, 0, NULL, NULL },
	{ "Sx", BOTH_WAYS, plain, I, NULL, NULL }, { "Sy", BOTH_WAYS, plain, B, NULL, NULL },
	{ "Tn", BOTH_WAYS, plain, SAME, NULL, NULL }, { "Va", BOTH_WAYS, plain, I, NULL, NULL },
	{ "Xr", BOTH_WAYS, xr, 0, NULL, NULL }, { "Fr", BOTH_WAYS, plain, I, NULL, NULL },
	{ "At", BOTH_WAYS, at, 0, NULL, NULL }, { "Bx", BOTH_WAYS, bx, 0, NULL, NULL },
	{ "Bsx", BOTH_WAYS, fixed, 0, "BSD/OS", NULL },
	{ "Nx", BOTH_WAYS, fixed, 1, "NetBSD", NULL },
	{ "Fx", BOTH_WAYS, fixed, 0, "FreeBSD", NULL },
	{ "Ox", BOTH_WAYS, fixed, 0, "OpenBSD", NULL },
	{ "Dx", BOTH_WAYS, fixed, 0, "DragonFly", NULL },
	{ "Ux", BOTH_WAYS, fixed, 0, "Unix", NULL },
	{ "Ud", 0, fixed, 0, "currently under development.", NULL },
	{ "Bt", 0, fixed, 0, "is currently in beta test.", NULL },
	ENCLOSURE("Aq", "Ao", "Ac", "\\(la", "\\(ra"),
	ENCLOSURE("Bq", "Bo", "Bc", "[", "]"),
	ENCLOSURE("Brq", "Bro", "Brc", "{", "}"),
	ENCLOSURE("Dq", "Do", "Dc", "\\(lq", "\\(rq"),
	ENCLOSURE("Op", "Oo", "Oc", "[", "]"),
	ENCLOSURE("Pq", "Po", "Pc", "(", ")"),
	ENCLOSURE("Qq", "Qo", "Qc", "\"", "\""),
	ENCLOSURE("Sq", "So", "Sc", "\\(oq", "\\(cq"),
	{ "Ql", BOTH_WAYS, enclosed, SAME, "\\(oq", "\\(cq" },
	{ "En", BOTH_WAYS, enclosed, SAME, NULL, NULL },
	{ "Es", BOTH_WAYS, es, 0, NULL, NULL },
	{ "Eo", BOTH_WAYS, eo, 0, NULL, NULL }, { "Ec", BOTH_WAYS, ec, 0, NULL, NULL },
	{ "Xo", BOTH_WAYS, explicit_, SAME, "", "" },
	{ "Xc", BOTH_WAYS, closing, SAME, "Xo", NULL },
	{ "Bf", 0, bf, 0, NULL, NULL }, { "Ef", 0, ending, 0, "Bf", NULL },
	{ "Bk", 0, bk, 0, NULL, NULL }, { "Ek", 0, closing, 0, "Bk", NULL },
	{ "Rs", 0, rs, 0, NULL, NULL }, { "Re", 0, re, 0, NULL, NULL },
	{ "%A", 0, part, SAME, NULL, NULL }, { "%B", 0, part, I, NULL, NULL },
	{ "%C", 0, part, SAME, NULL, NULL }, { "%D", 0, part, SAME, NULL, NULL },
	{ "%I", 0, part, I, NULL, NULL }, { "%J", 0, part, I, NULL, NULL },
	{ "%N", 0, part, SAME, NULL, NULL }, { "%O", 0, part, SAME, NULL, NULL },
	{ "%P", 0, part, SAME, NULL, NULL }, { "%Q", 0, part, SAME, NULL, NULL },
	{ "%R", 0, part, SAME, NULL, NULL }, { "%T", 0, part, I, NULL, NULL },
	{ "%U", 0, part, SAME, NULL, NULL }, { "%V", 0, part, SAME, NULL, NULL },
	{ "Tg", 0, nothing, 0, NULL, NULL }, { "Db", 0, nothing, 0, NULL, NULL },
	{ "Hf", 0, plain, SAME, NULL, NULL },
};
#undef R
#undef B
#undef I

static const struct macro *
lookup(const char *s)
{
	for (size_t i = 0; i < COUNT(macros); i++)
		if (!strcmp(macros[i].name, s))
			return &macros[i];
	return NULL;
}

/* A date like 2026-12-31 as December 31, 2026. Others stay as they are. */
static char *
date(const char *s)
{
	static const char *const months[] = { "January", "February", "March", "April", "May",
	    "June", "July", "August", "September", "October", "November", "December" };
	char text[64], month[16];
	int y, m, day;

	if (!strncmp(s, "$Mdocdate", 9)) {
		s += 9;
		s += strspn(s, ": ");
		if (sscanf(s, "%15[A-Za-z] %d %d", month, &day, &y) == 3)
			snprintf(text, sizeof(text), "%s %d, %d", month, day, y);
		else
			snprintf(text, sizeof(text), "%s", s);
		return copy(text, strlen(text));
	}
	if (sscanf(s, "%4d-%2d-%2d", &y, &m, &day) == 3 && m >= 1 && m <= 12) {
		snprintf(text, sizeof(text), "%s %d, %d", months[m - 1], day, y);
		return copy(text, strlen(text));
	}
	if (sscanf(s, "%15[A-Za-z] %d, %d", month, &day, &y) == 3)
		for (m = 0; m < 12; m++)
			if (!strncmp(months[m], month, strlen(month)) && strlen(month) >= 3) {
				snprintf(text, sizeof(text), "%s %d, %d", months[m], day, y);
				return copy(text, strlen(text));
			}
	return copy(s, strlen(s));
}

static char *
joined(struct doc *d, int i)
{
	struct buf b = { 0 };

	add(&b, "", 0);
	for (; i < d->n; i++) {
		if (b.n)
			addc(&b, ' ');
		adds(&b, d->arg[i]);
	}
	return b.s;
}

static void
set(char **to, char *s)
{
	free(*to);
	*to = s;
}

/* .Dd, .Dt, and .Os */
static void
prologue(struct doc *d, const char *name_)
{
	struct about *a = d->about;
	char *s;

	if (name_[1] == 'd') {
		s = joined(d, 0);
		set(&a->date, date(s));
		free(s);
	} else if (name_[1] == 't') {
		if (d->n > 0)
			set(&a->title, copy(d->arg[0], strlen(d->arg[0])));
		if (d->n > 1)
			set(&a->section, copy(d->arg[1], strlen(d->arg[1])));
		if (d->n > 2)
			set(&a->arch, copy(d->arg[2], strlen(d->arg[2])));
	} else if (d->n) {
		set(&a->os, joined(d, 0));
	} else {
		set(&a->os, copy(a->os_default, strlen(a->os_default)));
	}
}

static char *
title_of(const struct about *a)
{
	struct buf b = { 0 };

	adds(&b, a->title ? a->title : "UNTITLED");
	if (a->section && *a->section) {
		adds(&b, "(");
		adds(&b, a->section);
		adds(&b, ")");
	}
	return b.s;
}

static void
start(struct doc *d)
{
	struct buf v = { 0 };
	const char *volume = about_volume(d->about->section);
	char *title = title_of(d->about);

	d->started = true;
	adds(&v, volume ? volume : "LOCAL");
	if (d->about->arch) {
		adds(&v, " (");
		adds(&v, d->about->arch);
		adds(&v, ")");
	}
	d->o->to->start(d->o, title, v.s);
	free(title);
	free(v.s);
}

/* The head of an item or section is over when its line is, unless something's still open. */
static void
line_ends(struct doc *d)
{
	if (d->head_of && d->blocks <= d->head)
		end_head(d);
}

static void
macro(struct doc *d, struct line *l)
{
	struct out *o = d->o;
	const struct macro *m = lookup(l->name);
	struct list *list;
	int i, last;
	bool row;
	char *text;

	if (!m) {
		if (!d->started)
			return;
		if (!strcmp(l->name, "sp") || !strcmp(l->name, "br")) {
			if (d->pp)
				return;
			d->before = S_NONE;
		}
		if (!out_request(o, l->name, l->text) && !roff_knows(l->name))
			complain(d->number, "no such macro: %s", l->name);
		return;
	}
	text = l->text + strlen(l->text);
	while (text > l->text && text[-1] == ' ' && !(text - 1 > l->text && text[-2] == '\\'))
		*--text = '\0';
	d->n = roff_split(l->text, &d->arg, &d->quoted);
	if (!strcmp(m->name, "Dd") || !strcmp(m->name, "Dt") || !strcmp(m->name, "Os")) {
		if (!d->started)
			prologue(d, m->name);
		goto done;
	}
	if (!d->started)
		start(d);
	d->first = true;
	list = list_now(d);
	row = list && list->kind == LIST_COLUMN && !list->open && m->run != it &&
	    m->run != ending && m->run != pp;
	if (row)
		it(d, lookup("It"), 0);
	/* A blank line that's due comes before all that shows something. */
	if (d->pp && m->run != pp && m->run != bd && m->run != bl && m->run != it &&
	    m->run != sh && m->run != rs && m->run != sm && m->run != bk && m->run != nothing &&
	    !(m->run == ending && (!strcmp(m->name, "El") || !strcmp(m->name, "Ek"))))
		due(d), d->before = S_NONE;
	if (m->run == ending && !strcmp(m->name, "El") && d->pp && list && !list->compact)
		d->pp = false;
	o->keep = false;
	o->keep_soon = d->keeps || (!d->loose && synopsis(d) && opened(d, "Nm") >= 0);
	i = m->run(d, m, 0);
	if (row && list_now(d) == list)
		list->open = false;
	d->first = false;
	if (m->run != ft && m->run != cd && m->run != fd && m->run != include &&
	    m->run != function && m->run != fo && m->run != fc && m->run != name &&
	    m->run != nothing && m->run != sm && m->run != bk && d->arguments < 0)
		d->before = S_NONE;
	if (m->flags & PARSE)
		rest(d, i, d->n);
	o->keep = o->keep_soon = false;
	line_ends(d);
	/* A mark at the end can end a sentence. */
	last = d->n;
	if (last > 0 && m->run != lk && m->run != it && m->run != part && !d->quoted[last - 1] && mark(d, last - 1) == CLOSES &&
	    strchr(".!?", *d->arg[last - 1]) && !o->glue)
		o->sentence = true;
	if (o->as_is && !o->glue && !d->head_of && m->run != pp)
		o->to->newline(o);
done:
	free(d->arg);
	free(d->quoted);
	d->arg = NULL;
	d->quoted = NULL;
}

static void
text(struct doc *d, char *s)
{
	struct out *o = d->o;
	struct list *l = list_now(d);

	if (!d->started) {
		if (!s[strspn(s, " ")])
			return;
		start(d);
	}
	if (!s[strspn(s, " ")] && !o->as_is) {
		if (!d->pp)
			out_line(o, s);
		return;
	}
	due(d);
	if (l && l->kind == LIST_COLUMN && !l->open) {
		char *none[1] = { s }, **was = d->arg;

		d->arg = none;
		it(d, lookup("It"), 0);
		if (!cells(d, s))
			say(d, s);
		if (list_now(d) == l)
			l->open = false;
		d->arg = was;
		return;
	}
	if (d->arguments < 0)
		d->before = S_NONE;
	if (d->tight && !d->tight_soon)
		o->glue = true;
	d->tight_soon = false;
	d->said++;
	out_line(o, s);
	line_ends(d);
}

void
mdoc(struct out *o, struct roff *r, struct line *l, struct about *a)
{
	struct doc d = { .o = o, .roff = r, .about = a, .arguments = -1, .head = -1 };
	char *title;

	do {
		switch (l->kind) {
		case L_TEXT:
			text(&d, l->text);
			break;
		case L_MACRO:
			d.number = l->number;
			macro(&d, l);
			break;
		case L_TABLE:
			if (!d.started)
				start(&d);
			due(&d);
			d.said++;
			table(o, l->text);
			break;
		case L_EQUATION:
			if (!d.started)
				start(&d);
			due(&d);
			equation(o, l->text, NULL);
			break;
		}
	} while (!o->enough && roff_line(r, l));
	if (!d.started)
		start(&d);
	shut_down_to(&d, 0);
	title = title_of(a);
	o->to->finish(o, a->os ? a->os : "", a->date ? a->date : "", title);
	free(title);
	free(d.name);
	free(d.block);
	free(d.es);
	free(d.en);
	for (size_t i = 0; i < COUNT(d.ref); i++)
		free(d.ref[i].s);
}
