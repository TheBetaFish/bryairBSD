/* SPDX-License-Identifier: 0BSD */
/* Instead of showing a page, this collects what it marks: its names, options, files and so on. */
#include <err.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "find.h"
#include "man.h"

#define DEEP	32

struct state {
	struct keys *to;
	struct buf text;
	size_t at[DEEP];
	char *what[DEEP];
	int deep, level;
	size_t heading;
	size_t about;		/* where .Nd is: everything up to the next heading belongs to it */
	bool name, had_about;
};

/* There's only one page at a time. */
static struct state now;

void
keys_add(struct keys *k, const char *name, const char *value)
{
	value += strspn(value, " \n");
	if (!*value)
		return;
	if (k->n == k->room) {
		k->room = k->room * 2 + 32;
		if (!(k->key = realloc(k->key, (size_t)k->room * sizeof(*k->key))))
			err(6, NULL);
	}
	k->key[k->n].name = copy(name, strlen(name));
	k->key[k->n++].value = copy(value, strlen(value));
}

void
keys_free(struct keys *k)
{
	for (int i = 0; i < k->n; i++) {
		free(k->key[i].name);
		free(k->key[i].value);
	}
	free(k->key);
	free(k->title);
	free(k->section);
	free(k->arch);
	memset(k, 0, sizeof(*k));
}

static void
words(struct out *o, const char *s)
{
	if (!o->glue && now.text.n && now.text.s[now.text.n - 1] != '\n')
		addc(&now.text, ' ');
	o->glue = o->sentence = o->fresh = false;
	as_plain(o, s, &now.text);
}

static void
newline(struct out *o)
{
	if (now.text.n && now.text.s[now.text.n - 1] != '\n')
		addc(&now.text, '\n');
	o->glue = true;
	o->sentence = false;
}

static bool
line(struct out *o)
{
	newline(o);
	return now.text.n > 0;
}

static void
space(struct out *o, int n)
{
	(void)n;
	newline(o);
}

/* man(7) has no marks for names: they're what's before the dash in the section NAME. */
static void
names_end(void)
{
	char *s, *dash, *p;

	if (!now.name)
		return;
	now.name = false;
	add(&now.text, "", 0);
	s = now.text.s + now.heading;
	for (p = s; *p; p++)
		if (*p == '\n')
			*p = ' ';
	if (now.had_about) {
		keys_add(now.to, "Nd", now.text.s + now.about);
		return;
	}
	for (dash = s; (dash = strchr(dash, ' ')); dash++) {
		size_t n = strspn(dash, " ");

		if (!strncmp(dash + n, "- ", 2) || !strncmp(dash + n, "-- ", 3))
			n += strspn(dash + n, "-");
		else if (!strncmp(dash + n, "\xe2\x80\x93", 3) || !strncmp(dash + n, "\xe2\x80\x94", 3))
			n += 3;
		else
			continue;
		*dash = '\0';
		keys_add(now.to, "Nd", dash + n);
		break;
	}
	for (p = strtok(s, ","); p; p = strtok(NULL, ",")) {
		size_t n;

		p += strspn(p, " ");
		for (n = strlen(p); n && p[n - 1] == ' '; n--)
			p[n - 1] = '\0';
		if (*p && (dash || !strchr(p, ' ')))
			keys_add(now.to, "Nm", p);
	}
}

static void
heading(struct out *o, int level, bool begins)
{
	const char *s;

	newline(o);
	if (begins) {
		if (level == 1)
			names_end();
		now.level = level;
		now.heading = now.text.n;
		o->fresh = true;
		return;
	}
	level = now.level;
	add(&now.text, "", 0);
	s = now.text.s + now.heading;
	if (level == 1 && !strncasecmp(s, "NAME\n", 5)) {
		now.name = true;
		now.heading = now.text.n;
	} else if (now.to->names) {
		o->enough = true;
	} else {
		char *one = copy(s, strcspn(s, "\n"));

		keys_add(now.to, level == 1 ? "Sh" : "Ss", one);
		free(one);
	}
	o->fresh = true;
}

static void
span(struct out *o, const char *what, const char *to)
{
	(void)o;
	(void)to;
	if (what) {
		if (now.deep < DEEP) {
			now.at[now.deep] = now.text.n;
			free(now.what[now.deep]);
			now.what[now.deep] = copy(what, strlen(what));
		}
		now.deep++;
	} else if (now.deep > 0 && --now.deep < DEEP) {
		add(&now.text, "", 0);
		what = now.what[now.deep];
		if (!strcmp(what, "Nd")) {
			if (now.name && !now.had_about) {
				now.about = now.at[now.deep];
				now.had_about = true;
			}
		} else if (!now.to->names || (now.name && !strcmp(what, "Nm"))) {
			keys_add(now.to, what, now.text.s + now.at[now.deep]);
		}
	}
}

static void
start(struct out *o, const char *title, const char *volume)
{
	(void)title;
	(void)volume;
	o->glue = true;
}

static void
finish(struct out *o, const char *left, const char *middle, const char *right)
{
	(void)left;
	(void)middle;
	(void)right;
	(void)o;
}

static void
block(struct out *o, int kind, int n, bool begins)
{
	(void)kind;
	(void)n;
	(void)begins;
	newline(o);
}

static void
list(struct out *o, struct list *l, int what)
{
	(void)what;
	l->items++;
	newline(o);
}

static void
put_table(struct out *o, struct table *t)
{
	newline(o);
	for (int i = 0; i < t->rows; i++)
		for (int c = 0; c < t->columns; c++)
			if (t->row[i].cell[c].text)
				words(o, t->row[i].cell[c].text);
	newline(o);
}

static const struct out_to collector = {
	.start = start, .finish = finish, .heading = heading, .words = words,
	.newline = newline, .line = line, .space = space, .span = span, .block = block,
	.list = list, .table = put_table,
};

void
keys_begin(struct out *o, struct keys *k)
{
	memset(&now, 0, sizeof(now));
	now.to = k;
	o->to = &collector;
	o->utf8 = true;
}

void
keys_end(struct out *o)
{
	(void)o;
	names_end();
	for (int i = 0; i < DEEP; i++)
		free(now.what[i]);
	free(now.text.s);
	memset(&now, 0, sizeof(now));
}
