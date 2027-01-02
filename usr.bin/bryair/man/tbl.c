/* SPDX-License-Identifier: 0BSD */
/* Reads tables as tbl(7) has them. */
#include <err.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "man.h"

/* A row of the layout */
struct layout {
	struct tcell *cell;
	int cells, bar;
};

struct reading {
	struct table t;
	struct layout *layout;
	int layouts, at;
	int room;
	char tab;
	bool trim;
};

static void *
more(void *p, size_t n, size_t size)
{
	if (!(p = realloc(p, n * size)))
		err(6, NULL);
	return p;
}

static char *
next_line(char **s)
{
	char *line = *s, *end;

	if (!line || !*line)
		return NULL;
	if ((end = strchr(line, '\n')))
		*end++ = '\0';
	*s = end;
	return line;
}

/* What's before the layout, until a semicolon */
static void
options(struct reading *r, char *s)
{
	while (*s && *s != ';') {
		size_t n = strcspn(s, " \t,(;");
		char of = 0;

		if (s[n] == '(') {
			of = s[n + 1];
			s[n] = '\0';
		}
		if (!strncasecmp(s, "box", n) && n == 3)
			r->t.frame = 1;
		else if (!strncasecmp(s, "frame", n) && n == 5)
			r->t.frame = 1;
		else if (!strncasecmp(s, "doublebox", n) && n == 9)
			r->t.frame = 2;
		else if (!strncasecmp(s, "doubleframe", n) && n == 11)
			r->t.frame = 2;
		else if (!strncasecmp(s, "allbox", n) && n == 6)
			r->t.frame = 1, r->t.every = true;
		else if (n == 6 && (!strncasecmp(s, "center", n) || !strncasecmp(s, "centre", n)))
			r->t.centred = true;
		else if (!strncasecmp(s, "nospaces", n) && n == 8)
			r->trim = true;
		else if (of && !strncasecmp(s, "tab", n) && n == 3)
			r->tab = of;
		else if (of && !strncasecmp(s, "decimalpoint", n) && n == 12)
			r->t.point = of;
		s += n;
		if (of) {
			s += 2;
			s += strcspn(s, ")");
			s += *s == ')';
		}
		s += strspn(s, " \t,");
	}
}

static void
columns_to(struct reading *r, int n)
{
	struct table *t = &r->t;

	if (n <= t->columns)
		return;
	t->width = more(t->width, (size_t)n, sizeof(*t->width));
	t->gap = more(t->gap, (size_t)n, sizeof(*t->gap));
	t->same = more(t->same, (size_t)n, sizeof(*t->same));
	t->rest = more(t->rest, (size_t)n, sizeof(*t->rest));
	for (; t->columns < n; t->columns++) {
		t->width[t->columns] = 0;
		t->gap[t->columns] = -1;
		t->same[t->columns] = t->rest[t->columns] = false;
	}
}

/* What comes after the letter of a cell of the layout */
static char *
modifiers(struct reading *r, struct tcell *c, int column, char *s)
{
	struct table *t = &r->t;

	for (;;) {
		s += strspn(s, " \t");
		if (*s >= '0' && *s <= '9') {
			int gap = (int)strtol(s, &s, 10);

			if (gap > 200)
				gap = 200;
			if (gap > t->gap[column])
				t->gap[column] = gap;
			continue;
		}
		switch (*s) {
		case 'b': case 'B':
			c->font |= BOLD;
			break;
		case 'i': case 'I':
			c->font |= ITALIC;
			break;
		case 'e': case 'E':
			t->same[column] = true;
			break;
		case 'x': case 'X':
			t->rest[column] = true;
			break;
		case 'z': case 'Z':
			c->ignore = true;
			break;
		case 'd': case 'D': case 't': case 'T': case 'u': case 'U':
			break;
		case 'f': case 'F': {
			size_t n = s[1] == '(' ? strcspn(s, ")") - 2 : 1;
			char *name = s + 1 + (s[1] == '(');
			int font;

			if (s[1] != '(' && s[1] && s[2] && !strchr(" \t.,", s[2]))
				n = 2;
			if (!s[1])
				return s + 1;
			font = font_named(name, n);
			if (font < 0 && n == 2) {
				n = 1;
				font = font_named(name, n);
			}
			if (font >= 0)
				c->font = font;
			s = name + n - (s[1] != '(');
			if (s[1] == ')')
				s++;
			else if (!*s)
				return s;
			break;
		}
		case 'w': case 'W': {
			long v = 0;
			char *end;
			size_t n;

			s++;
			if (*s == '(') {
				end = s + strcspn(s, ")");
				roff_length(s + 1, (int)(end - s - 1), 'n', &v);
				s = end + (*end == ')');
			} else {
				n = strspn(s, "0123456789");
				if (s[n] == '.' && s[n + 1] >= '0' && s[n + 1] <= '9')
					n += 1 + strspn(s + n + 1, "0123456789");
				roff_length(s, (int)n, 'n', &v);
				s += n;
			}
			v = (v + PER_COLUMN / 2) / PER_COLUMN;
			if (v > 1000)
				v = 1000;
			if (v > t->width[column])
				t->width[column] = (int)v;
			continue;
		}
		case 'p': case 'P': case 'v': case 'V': case 'm': case 'M':
			s++;
			if (*s == '(') {
				s += strcspn(s, ")");
				s += *s == ')';
			} else {
				s += strspn(s, "+-");
				s += strspn(s, "0123456789");
			}
			continue;
		case '|':
			c->bar = c->bar < 2 ? c->bar + 1 : 2;
			break;
		default:
			return s;
		}
		s++;
	}
}

/* A line of the layout. Tells if there are more. */
static bool
layout(struct reading *r, char *s)
{
	static const char keys[] = "lcrnas^_=";
	struct layout *l = NULL;

	for (;;) {
		char key;
		struct tcell *c;
		const char *k;

		if (!l) {
			r->layout = more(r->layout, (size_t)r->layouts + 1, sizeof(*r->layout));
			l = &r->layout[r->layouts++];
			memset(l, 0, sizeof(*l));
		}
		s += strspn(s, " \t");
		if (*s == '|' && !l->cells) {
			l->bar = l->bar < 2 ? l->bar + 1 : 2;
			s++;
			continue;
		}
		if (*s == '.')
			return false;
		if (!*s)
			return true;
		if (*s == ',') {
			s++;
			l = NULL;
			continue;
		}
		key = *s >= 'A' && *s <= 'Z' ? (char)(*s + 32) : *s;
		if (key == '-')
			key = '_';
		if (!(k = strchr(keys, key))) {
			s++;
			continue;
		}
		s++;
		l->cell = more(l->cell, (size_t)l->cells + 1, sizeof(*l->cell));
		c = &l->cell[l->cells];
		memset(c, 0, sizeof(*c));
		c->kind = (const int[]){ CELL_LEFT, CELL_CENTRE, CELL_RIGHT, CELL_NUMBER,
		    CELL_LEFT, CELL_ACROSS, CELL_DOWN, CELL_LINE, CELL_DOUBLE }[k - keys];
		columns_to(r, l->cells + 1);
		s = modifiers(r, c, l->cells++, s);
	}
}

static struct trow *
new_row(struct reading *r, bool of_data)
{
	struct table *t = &r->t;
	struct trow *row;
	struct layout *l = &r->layout[r->at];

	if (t->rows == r->room) {
		r->room = r->room * 2 + 16;
		t->row = more(t->row, (size_t)r->room, sizeof(*t->row));
	}
	row = &t->row[t->rows++];
	row->rule = 0;
	row->bar = l->bar;
	row->cell = grab((size_t)t->columns + 1, sizeof(*row->cell));
	for (int i = 0; i < l->cells; i++)
		row->cell[i] = l->cell[i];
	if (of_data && r->at < r->layouts - 1)
		r->at++;
	return row;
}

static char *
trimmed(struct reading *r, char *s)
{
	if (r->trim) {
		size_t n;

		s += strspn(s, " ");
		n = strlen(s);
		while (n && s[n - 1] == ' ')
			s[--n] = '\0';
	}
	return s;
}

static void
fill(struct reading *r, struct tcell *c, char *s)
{
	if (c->kind == CELL_DOWN || c->kind == CELL_LINE || c->kind == CELL_DOUBLE)
		return;
	s = trimmed(r, s);
	if (!strcmp(s, "\\^"))
		c->kind = CELL_DOWN;
	else if (!strcmp(s, "_") || !strcmp(s, "\\_"))
		c->kind = CELL_LINE, c->inside = *s == '\\', c->of_data = true;
	else if (!strcmp(s, "=") || !strcmp(s, "\\="))
		c->kind = CELL_DOUBLE, c->inside = *s == '\\', c->of_data = true;
	else
		c->text = copy(s, strlen(s));
}

static bool
only_lines(const struct layout *l, int columns)
{
	for (int i = 0; i < l->cells; i++)
		if (l->cell[i].kind != CELL_LINE && l->cell[i].kind != CELL_DOUBLE)
			return false;
	return l->cells == columns;
}

/* A line of data, which takes more if it has blocks of text */
static void
data(struct reading *r, char *s, char **from)
{
	struct trow *row;
	int i = 0;

	if ((*s == '_' || *s == '=') && !s[1]) {
		new_row(r, false)->rule = *s == '_' ? 1 : 2;
		return;
	}
	/* Rows of the layout that are only lines don't take any data. */
	while (only_lines(&r->layout[r->at], r->t.columns) && r->at < r->layouts - 1)
		new_row(r, true);
	row = new_row(r, true);
	while (s) {
		char *tab = strchr(s, r->tab);

		if (tab)
			*tab++ = '\0';
		while (i < r->t.columns && row->cell[i].kind == CELL_ACROSS)
			i++;
		if (!strcmp(s, "T{")) {
			struct buf b = { 0 };
			char *line;

			add(&b, "", 0);
			tab = NULL;
			while ((line = next_line(from))) {
				if (line[0] == 'T' && line[1] == '}' &&
				    (!line[2] || line[2] == r->tab)) {
					tab = line[2] ? line + 3 : NULL;
					break;
				}
				if (*line == '.')
					continue;
				if (b.n && *line)
					addc(&b, ' ');
				adds(&b, line);
			}
			if (i < r->t.columns && row->cell[i].kind < CELL_ACROSS) {
				row->cell[i].text = b.s;
				row->cell[i].block = true;
			} else {
				free(b.s);
			}
		} else if (i < r->t.columns) {
			fill(r, &row->cell[i], s);
		}
		i++;
		s = tab;
	}
}

void
table(struct out *o, char *s)
{
	struct reading r = { .tab = '\t', .t.point = '.' };
	char *line;
	size_t n;
	bool in_layout = true;

	if ((line = next_line(&s))) {
		n = strlen(line);
		while (n && (line[n - 1] == ' ' || line[n - 1] == '\t'))
			n--;
		if (n && line[n - 1] == ';')
			options(&r, line);
		else
			in_layout = layout(&r, line);
	}
	while ((line = next_line(&s))) {
		if (in_layout && *line != '.') {
			in_layout = layout(&r, line);
			continue;
		}
		if (!strncmp(line, ".T&", 3)) {
			r.at = in_layout ? r.at : r.layouts;
			in_layout = true;
			continue;
		}
		in_layout = false;
		if (!r.layouts)
			continue;
		if (*line == '.' && !(line[1] >= '0' && line[1] <= '9'))
			continue;
		data(&r, line, &s);
	}
	if (r.at >= r.layouts)
		r.at = r.layouts - 1;
	if (r.t.rows && r.t.columns)
		o->to->table(o, &r.t);
	for (int i = 0; i < r.t.rows; i++) {
		for (int c = 0; c < r.t.columns; c++)
			free(r.t.row[i].cell[c].text);
		free(r.t.row[i].cell);
	}
	for (int i = 0; i < r.layouts; i++)
		free(r.layout[i].cell);
	free(r.layout);
	free(r.t.row);
	free(r.t.width);
	free(r.t.gap);
	free(r.t.same);
	free(r.t.rest);
}
