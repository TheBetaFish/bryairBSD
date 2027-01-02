/* SPDX-License-Identifier: 0BSD */
/* The older language of manual pages, as man(7) has it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "man.h"

#define WIDTH	7		/* of a tag, if none is given */
#define DEEP	32

struct page {
	struct out *o;
	struct roff *roff;
	struct about *about;
	char **arg;
	int n;
	int margin, width, distance;	/* .RS, .TP's width, .PD */
	int margins[DEEP], widths[DEEP], deep;
	size_t item_at;		/* how much there was when a paragraph with a tag began */
	bool blank;		/* right after the blank line of a paragraph */
	bool started, heading, tag, in_tag, synopsis;
	char next;		/* the font for the next line: B, I, R for small ones */
	char *uri;
	struct list *list;
	bool link_text;
};

static const char *const macros[] = {
	"TH", "SH", "SS", "PP", "P", "LP", "IP", "TP", "TQ", "HP", "PD", "RS", "RE", "EX", "EE",
	"in", "B", "I", "SB", "SM", "BI", "BR", "IB", "IR", "RB", "RI", "R", "UR", "UE", "MT",
	"ME", "MR", "SY", "YS", "OP", "DT", "AT", "UC",
};

static void
say(struct page *p, const char *s)
{
	p->blank = false;
	p->o->to->words(p->o, s);
}

static void
font(struct page *p, int f)
{
	if (f != ROMAN && p->heading)
		f |= BOLD;
	else if (p->heading)
		f = BOLD;
	p->o->font = p->o->font_before = f;
}

static void
end_list(struct page *p)
{
	if (!p->list)
		return;
	p->o->to->list(p->o, p->list, AT_END);
	free(p->list);
	p->list = NULL;
}

static void
blank_line(struct page *p)
{
	if (!p->o->fresh && !p->blank)
		p->o->to->space(p->o, p->distance);
	else
		p->o->to->newline(p->o);
	p->blank = true;
}

static void
paragraph(struct page *p)
{
	end_list(p);
	p->o->to->newline(p->o);
	p->o->left = p->margin;
	p->width = WIDTH;
	if (p->synopsis)
		p->synopsis = false;
}

/* A paragraph with something in front. Each is a list of its own for pages on paper. */
static void
item(struct page *p, int kind, int width, bool space)
{
	struct out *o = p->o;

	o->to->newline(o);
	o->left = p->margin;
	if (space)
		blank_line(p);
	p->blank = false;
	if (!p->list) {
		p->list = grab(1, sizeof(*p->list));
		p->list->kind = kind;
		p->list->least = 1;
		p->list->width = width;
		o->to->list(o, p->list, AT_START);
	}
	p->list->kind = kind;
	p->list->width = width;
	p->list->left = p->margin;
	o->to->list(o, p->list, AT_ITEM);
	p->item_at = space ? o->buf.n : 0;
}

static int
length(const char *s, int otherwise)
{
	long v;

	if (!roff_length(s, (int)strlen(s), 'n', &v))
		return otherwise;
	return (int)((v + (v < 0 ? -PER_COLUMN : PER_COLUMN) / 2) / PER_COLUMN);
}

/* One after another in a font, or in two by turns without blanks between */
static void
fonts(struct page *p, const char *name, int from)
{
	int f[2];

	for (int i = 0; i < 2; i++)
		f[i] = name[i] == 'B' ? BOLD : name[i] == 'I' ? ITALIC : ROMAN;
	if (p->n <= from)
		return;
	if (!name[1]) {
		font(p, f[0]);
		for (int i = from; i < p->n; i++)
			say(p, p->arg[i]);
	}
	for (int i = from; i < p->n && name[1]; i++) {
		if (p->heading)
			p->o->font = p->o->font_before = f[(i - from) % 2];
		else
			font(p, f[(i - from) % 2]);
		if (i > from)
			p->o->glue = true;
		say(p, p->arg[i]);
	}
	font(p, ROMAN);
}

static void
start(struct page *p)
{
	struct buf t = { 0 };
	struct about *a = p->about;
	const char *v = a->volume ? a->volume : about_volume(a->section);

	p->started = true;
	adds(&t, a->title ? a->title : "");
	adds(&t, "(");
	adds(&t, a->section ? a->section : "");
	adds(&t, ")");
	p->o->to->start(p->o, t.s, v ? v : "");
	p->margin = p->o->left;
	free(t.s);
}

static void
title(struct page *p)
{
	struct about *a = p->about;
	char **to[] = { &a->title, &a->section, &a->date, &a->os, &a->volume };

	if (p->started)
		return;
	for (int i = 0; i < p->n && i < (int)COUNT(to); i++) {
		free(*to[i]);
		*to[i] = copy(p->arg[i], strlen(p->arg[i]));
	}
	if (a->volume && !*a->volume) {
		free(a->volume);
		a->volume = NULL;
	}
}

static void
end_heading(struct page *p)
{
	p->heading = p->o->heading = false;
	p->o->to->heading(p->o, 1, false);
	p->o->left = p->margin;
}

/* A line is over: so is a heading or tag that it was. */
static void
line_ends(struct page *p)
{
	if (p->o->glue && p->tag)
		return;
	if (p->heading) {
		end_heading(p);
	} else if (p->tag) {
		p->tag = false;
		font(p, ROMAN);
		if (p->list)
			p->o->to->list(p->o, p->list, AT_BODY);
	}
}

static void
end_link(struct page *p)
{
	if (!p->uri)
		return;
	p->o->to->span(p->o, NULL, NULL);
	say(p, "<");
	p->o->glue = true;
	say(p, p->uri);
	p->o->glue = true;
	say(p, ">");
	free(p->uri);
	p->uri = NULL;
	if (p->n) {
		p->o->glue = true;
		for (int i = 0; i < p->n; i++)
			say(p, p->arg[i]);
	}
}

static void
macro(struct page *p, struct line *l)
{
	struct out *o = p->o;
	const char *k = l->name;
	char *s, *last = NULL;
	size_t i;

	if (strcmp(k, "in") && strcmp(k, "ne") && strcmp(k, "DT"))
		p->next = 0;

	for (i = 0; i < COUNT(macros) && strcmp(k, macros[i]); i++)
		;
	if (i == COUNT(macros)) {
		if (!strcmp(k, "br") || !strcmp(k, "sp")) {
			if (p->blank) {
				p->blank = *k == 'b';
				return;
			}
		}
		p->blank = false;
		if (!out_request(o, k, l->text) && !roff_knows(k))
			complain(l->number, "no such macro: %s", k);
		return;
	}
	s = l->text + strlen(l->text);
	while (s > l->text && s[-1] == ' ' && !(s - 1 > l->text && s[-2] == '\\'))
		*--s = '\0';
	p->n = roff_split(l->text, &p->arg, NULL);
	if (!strcmp(k, "TH")) {
		title(p);
		free(p->arg);
		return;
	}
	if (!p->started)
		start(p);
	font(p, ROMAN);
	if (p->n)
		last = p->arg[p->n - 1];
	if (!strcmp(k, "SH") || !strcmp(k, "SS")) {
		if (p->list && !o->line_n && !o->word_n && o->buf.n == p->item_at)
			p->tag = false, p->blank = true;
		if (p->tag)
			line_ends(p);
		if (p->heading)
			end_heading(p);
		paragraph(p);
		if (p->blank)
			o->fresh = true;
		p->blank = false;
		p->margin = o->indent;
		p->deep = 0;
		o->as_is = false;
		o->to->heading(o, k[1] == 'H' ? 1 : 2, true);
		p->heading = o->heading = true;
		if (p->n) {
			for (int a = 0; a < p->n; a++)
				say(p, p->arg[a]);
			line_ends(p);
		}
	} else if (!strcmp(k, "PP") || !strcmp(k, "P") || !strcmp(k, "LP")) {
		paragraph(p);
		blank_line(p);
	} else if (!strcmp(k, "IP")) {
		if (p->n > 1)
			p->width = length(p->arg[1], p->width);
		item(p, LIST_TAG, p->width, true);
		if (p->n) {
			say(p, p->arg[0]);
			font(p, ROMAN);
		}
		o->to->list(o, p->list, AT_BODY);
	} else if (!strcmp(k, "TP") || !strcmp(k, "TQ")) {
		if (p->n)
			p->width = length(p->arg[0], p->width);
		item(p, LIST_TAG, p->width, k[1] == 'P');
		p->tag = true;
		free(p->arg);
		return;
	} else if (!strcmp(k, "HP")) {
		paragraph(p);
		if (p->n)
			p->width = length(p->arg[0], p->width);
		blank_line(p);
		o->once = p->margin;
		o->left = p->margin + p->width;
	} else if (!strcmp(k, "PD")) {
		long v = PER_LINE;

		if (p->n)
			roff_length(p->arg[0], (int)strlen(p->arg[0]), 'v', &v);
		p->distance = (int)((v + PER_LINE / 2) / PER_LINE);
	} else if (!strcmp(k, "RS")) {
		end_list(p);
		o->to->newline(o);
		if (p->deep < DEEP) {
			p->margins[p->deep] = p->margin;
			p->widths[p->deep] = p->width;
		}
		p->deep++;
		p->margin += p->n ? length(p->arg[0], p->width) : p->width;
		p->width = WIDTH;
		o->left = p->margin;
	} else if (!strcmp(k, "RE")) {
		int to = p->n ? atoi(p->arg[0]) - 1 : p->deep - 1;

		if (to >= 0 && to < p->deep) {
			end_list(p);
			o->to->newline(o);
			p->deep = to;
			if (to < DEEP) {
				p->margin = p->margins[to];
				p->width = p->widths[to];
			}
			o->left = p->margin;
		}
	} else if (!strcmp(k, "EX") || !strcmp(k, "EE")) {
		o->to->newline(o);
		o->as_is = k[1] == 'X';
	} else if (!strcmp(k, "in")) {
		o->to->newline(o);
		if (!p->n)
			o->left = p->margin;
		else
			o->left = (*p->arg[0] == '+' || *p->arg[0] == '-' ? o->left : 0) +
			    length(p->arg[0], 0);
	} else if (!strcmp(k, "DT")) {
		o->tabs_n = o->tabs_again = 0;
	} else if (!strcmp(k, "AT") || !strcmp(k, "UC")) {
		static const char *const all[][2] = { { "3", "7th Edition" }, { "4", "System III" },
		    { "5", "System V" }, { "-", "3rd Berkeley Distribution" },
		    { "4", "4th Berkeley Distribution" }, { "5", "4.2 Berkeley Distribution" },
		    { "6", "4.3 Berkeley Distribution" },
		    { "7", "4.4 Berkeley Distribution" } };
		bool bsd = *k == 'U';
		const char *v = all[bsd ? 3 : 0][1];

		for (i = bsd ? 3 : 0; i < (bsd ? COUNT(all) : 3); i++)
			if (p->n && !strcmp(p->arg[0], all[i][0]))
				v = all[i][1];
		free(p->about->os);
		p->about->os = copy(v, strlen(v));
	} else if (!strcmp(k, "UR") || !strcmp(k, "MT")) {
		free(p->uri);
		p->uri = p->n ? copy(p->arg[0], strlen(p->arg[0])) : NULL;
		if (p->uri)
			o->to->span(o, "UR", p->uri);
	} else if (!strcmp(k, "UE") || !strcmp(k, "ME")) {
		end_link(p);
		if (last && ends_sentence(last))
			o->sentence = true;
		line_ends(p);
	} else if (!strcmp(k, "MR")) {
		struct buf b = { 0 };

		for (int a = 0; a < p->n; a++) {
			adds(&b, a == 1 ? "(" : "");
			adds(&b, p->arg[a]);
			adds(&b, a == 1 ? ")" : "");
		}
		if (b.n)
			say(p, b.s);
		free(b.s);
		line_ends(p);
	} else if (!strcmp(k, "SY")) {
		end_list(p);
		o->to->newline(o);
		o->left = p->margin;
		blank_line(p);
		if (p->n) {
			font(p, BOLD);
			say(p, p->arg[0]);
			font(p, ROMAN);
			o->once = -1;
			o->left = p->margin + columns(p->arg[0]) + 1;
		}
	} else if (!strcmp(k, "YS")) {
		o->to->newline(o);
		o->left = p->margin;
	} else if (!strcmp(k, "OP")) {
		say(p, "[");
		o->glue = true;
		if (p->n) {
			font(p, BOLD);
			say(p, p->arg[0]);
		}
		if (p->n > 1) {
			font(p, ITALIC);
			say(p, p->arg[1]);
		}
		font(p, ROMAN);
		o->glue = true;
		say(p, "]");
		line_ends(p);
	} else {
		const char *f = !strcmp(k, "SB") ? "B" : !strcmp(k, "SM") ? "R" : k;

		if (!p->n) {
			p->next = f[1] ? 0 : *f;
			free(p->arg);
			return;
		}
		fonts(p, f, 0);
		if (!o->glue && ends_sentence(last))
			o->sentence = true;
		if (o->as_is && !o->glue && !p->tag && !p->heading)
			o->to->newline(o);
		line_ends(p);
	}
	free(p->arg);
}

static void
text(struct page *p, char *s)
{
	if (!p->started) {
		if (!s[strspn(s, " ")])
			return;
		start(p);
	}
	if (!s[strspn(s, " ")] && !p->o->as_is) {
		if (!p->blank)
			out_line(p->o, s);
		return;
	}
	p->blank = false;
	if (p->next) {
		font(p, p->next == 'B' ? BOLD : p->next == 'I' ? ITALIC : ROMAN);
		p->next = 0;
		out_line(p->o, s);
		font(p, ROMAN);
	} else if (p->tag || p->heading) {
		bool as_is = p->o->as_is;

		p->o->as_is = false;
		out_line(p->o, s);
		p->o->as_is = as_is;
	} else {
		out_line(p->o, s);
	}
	line_ends(p);
}

void
man7(struct out *o, struct roff *r, struct line *l, struct about *a)
{
	struct page p = { .o = o, .roff = r, .about = a, .width = WIDTH, .distance = 1 };
	struct buf t = { 0 };

	do {
		switch (l->kind) {
		case L_TEXT:
			text(&p, l->text);
			break;
		case L_MACRO:
			macro(&p, l);
			break;
		case L_TABLE:
		case L_EQUATION:
			if (!p.started)
				start(&p);
			p.blank = false;
			if (l->kind == L_TABLE)
				table(o, l->text);
			else
				equation(o, l->text, NULL);
			break;
		}
	} while (!o->enough && roff_line(r, l));
	if (!p.started)
		start(&p);
	p.n = 0;
	end_link(&p);
	if (p.heading)
		end_heading(&p);
	paragraph(&p);
	adds(&t, a->title ? a->title : "");
	adds(&t, "(");
	adds(&t, a->section ? a->section : "");
	adds(&t, ")");
	o->to->finish(o, a->os ? a->os : "", a->date ? a->date : "", t.s);
	free(t.s);
}
