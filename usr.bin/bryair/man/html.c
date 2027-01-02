/* SPDX-License-Identifier: 0BSD */
/* Pages for web browsers. They keep the distances that they have on paper. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "man.h"

#define DEEP	64

enum { PROSE, LITERAL, CENTRED, TO_RIGHT };

struct inside {
	const char *tag;
	int left;
	bool line;		/* there's only text in it, and no paragraphs */
};

/* There's only one page at a time. */
static struct {
	struct inside in[DEEP];
	int deep, too_deep;

	bool para;		/* one is open, */
	int kind, left, once;	/* and looks like this */
	int lines, gap;		/* ends of lines and empty ones that weren't needed yet */
	bool text;		/* there's something on this line */

	char *to[DEEP];		/* what links lead to, or NULL if there's none */
	int spans;
	int link;		/* the one that's open, or -1 */
	int font;

	size_t heading, contents;
	struct buf ids, toc;
} h;

static const char style[] =
    "body { max-width: 50em; margin: 1em auto; padding: 0 1em; line-height: 1.4;\n"
    "  font-family: sans-serif; }\n"
    "header, footer { display: flex; justify-content: space-between; }\n"
    "h1, h2 { font-size: 1.1em; margin: 1.2em 0 0.4em; }\n"
    "h2 { font-size: 1em; }\n"
    "main { margin-left: 2em; }\n"
    "main > h1 { margin-left: -2em; }\n"
    "main > h2 { margin-left: -1em; }\n"
    "h1 a, h2 a { color: inherit; text-decoration: none; }\n"
    "p, pre, dl, ul, ol, table, dt, li { margin: 0.8em 0 0; }\n"
    "dd { margin: 0 0 0 4em; }\n"
    "p, pre { overflow-wrap: break-word; }\n"
    "pre, code { font-size: 0.95em; }\n"
    "pre { overflow-x: auto; line-height: 1.25; }\n"
    ".t, dd > :first-child, li > :first-child, td > :first-child { margin-top: 0; }\n"
    ".c { text-align: center; }\n"
    ".r { text-align: right; }\n"
    "ul.d { list-style-type: \"\\2013\\00a0\"; }\n"
    "td { vertical-align: top; padding: 0 1em 0 0; }\n"
    "table.f, .f td, td.b { border: 1px solid; border-collapse: collapse; }\n"
    "tr.l td { border-top: 1px solid; }\n"
    ".f td, td.b { padding: 0 0.5em; }\n"
    "@media (prefers-color-scheme: dark) { body { background: #1b1d21; color: #ddd; }\n"
    "  a { color: #8ab8ff; } }\n";

static void
character(struct buf *b, uint32_t c)
{
	if (c == '<')
		adds(b, "&lt;");
	else if (c == '>')
		adds(b, "&gt;");
	else if (c == '&')
		adds(b, "&amp;");
	else if (c == '"')
		adds(b, "&quot;");
	else if (c == '\t' || c == '\n' || c >= ' ')
		add_rune(b, c);
}

static void
quoted(struct buf *b, const char *s)
{
	while (*s) {
		uint32_t c;

		s += rune(s, &c);
		character(b, c);
	}
}

/* Fonts and links begin when there's text for them, and can't go on into the next paragraph. */
static void
inline_ends(struct out *o)
{
	if (h.font & BOLD)
		adds(&o->buf, h.font & ITALIC ? "</i></b>" : "</b>");
	else if (h.font & ITALIC)
		adds(&o->buf, "</i>");
	h.font = ROMAN;
	if (h.link >= 0)
		adds(&o->buf, "</a>");
	h.link = -1;
}

static void
inline_begins(struct out *o)
{
	int link = -1;

	for (int i = 0; i < h.spans && i < DEEP; i++)
		if (h.to[i])
			link = i;
	if (link == h.link && o->font == h.font)
		return;
	inline_ends(o);
	if (link >= 0) {
		adds(&o->buf, "<a href=\"");
		quoted(&o->buf, h.to[link]);
		adds(&o->buf, "\">");
	}
	if (o->font & BOLD)
		adds(&o->buf, "<b>");
	if (o->font & ITALIC)
		adds(&o->buf, "<i>");
	h.link = link;
	h.font = o->font;
}

static void
para_ends(struct out *o)
{
	inline_ends(o);
	if (h.para)
		adds(&o->buf, h.kind == LITERAL ? "</pre>\n" : "</p>\n");
	h.para = h.text = false;
}

static struct inside *
top(void)
{
	return &h.in[h.deep ? h.deep - 1 : 0];
}

static void
begin(struct out *o, const char *tag, int left, bool line, const char *more)
{
	char s[40];

	if (h.deep == DEEP) {
		h.too_deep++;
		return;
	}
	snprintf(s, sizeof(s), "<%s", tag);
	adds(&o->buf, s);
	adds(&o->buf, more);
	adds(&o->buf, line ? ">" : ">\n");
	h.in[h.deep++] = (struct inside){ tag, left, line };
	h.lines = h.gap = 0;
	h.text = false;
}

static void
end(struct out *o)
{
	if (h.too_deep) {
		h.too_deep--;
		return;
	}
	para_ends(o);
	adds(&o->buf, "</");
	adds(&o->buf, h.in[--h.deep].tag);
	adds(&o->buf, ">\n");
	h.lines = 0;
}

/* Ends the innermost of these tags that's in the one before, and all in it */
static void
end_to(struct out *o, const char *before, const char *a, const char *b)
{
	int i = h.deep;

	while (i > 1 && strcmp(h.in[i - 1].tag, before) && strcmp(h.in[i - 1].tag, a) &&
	    strcmp(h.in[i - 1].tag, b))
		i--;
	if (i > 1 && strcmp(h.in[i - 1].tag, before))
		while (h.deep >= i)
			end(o);
}

static void
newline(struct out *o)
{
	if (h.text)
		h.lines++;
	h.text = false;
	o->glue = true;
	o->sentence = false;
}

static bool
line(struct out *o)
{
	bool any = h.text;

	newline(o);
	return any;
}

static void
space(struct out *o, int n)
{
	newline(o);
	h.gap += n;
}

/* Pages can have something between the items of a list, but these here can't. */
static void
need_item(struct out *o)
{
	const char *tag = top()->tag;
	int gap = h.gap, lines = h.lines;

	if (!strcmp(tag, "dl"))
		begin(o, "dd", top()->left, false, "");
	else if (!strcmp(tag, "ul") || !strcmp(tag, "ol"))
		begin(o, "li", top()->left, false, "");
	else if (!strcmp(tag, "table"))
		begin(o, "tr", top()->left, false, "");
	if (!strcmp(top()->tag, "tr"))
		begin(o, "td", top()->left, true, "");
	h.gap = gap;
	h.lines = lines;
}

/* Everything that isn't text goes between paragraphs, and not in names of a list. */
static void
make_room(struct out *o)
{
	para_ends(o);
	need_item(o);
	if (h.deep && !strcmp(top()->tag, "dt")) {
		end(o);
		begin(o, "dd", o->left, false, "");
	}
}

static void
para_begins(struct out *o)
{
	int kind = o->centred ? CENTRED : o->to_right ? TO_RIGHT : o->as_is ? LITERAL : PROSE;
	int in, first = o->once >= 0 ? o->once - o->left : 0;
	char s[80];

	need_item(o);
	in = o->left - top()->left;
	if (top()->line) {
		if (h.lines || h.gap)
			adds(&o->buf, "<br>");
		h.lines = h.gap = 0;
		o->once = -1;
		return;
	}
	if (h.para && kind == h.kind && o->left == h.left && o->once < 0 && h.once < 0 &&
	    (!h.gap || kind == LITERAL)) {
		for (int i = 0; i < h.lines + h.gap; i++)
			adds(&o->buf, kind == LITERAL ? "\n" : "<br>\n");
		h.lines = h.gap = 0;
		return;
	}
	para_ends(o);
	adds(&o->buf, kind == LITERAL ? "<pre" : "<p");
	if (kind == CENTRED || kind == TO_RIGHT || !h.gap) {
		adds(&o->buf, " class=\"");
		adds(&o->buf, kind == CENTRED ? "c" : kind == TO_RIGHT ? "r" : "");
		adds(&o->buf, h.gap ? "" : kind == CENTRED || kind == TO_RIGHT ? " t" : "t");
		adds(&o->buf, "\"");
	}
	if (in > 0 || (first && kind != LITERAL)) {
		adds(&o->buf, " style=\"");
		if (in > 0) {
			snprintf(s, sizeof(s), "margin-left: %dch;", in);
			adds(&o->buf, s);
		}
		if (first && kind != LITERAL) {
			snprintf(s, sizeof(s), "%stext-indent: %dch;", in > 0 ? " " : "", first);
			adds(&o->buf, s);
		}
		adds(&o->buf, "\"");
	}
	addc(&o->buf, '>');
	h.para = true;
	h.kind = kind;
	h.left = o->left;
	h.once = o->once;
	o->once = -1;
	h.lines = h.gap = 0;
}

static void
words(struct out *o, const char *s)
{
	uint32_t c;

	if (!*s)
		return;
	if (!h.text && (!top()->line || h.lines || h.gap))
		para_begins(o);
	else if (!o->glue)
		addc(&o->buf, ' ');
	h.text = true;
	o->glue = o->sentence = o->fresh = false;
	while (*s) {
		struct esc e = { .kind = E_CHAR };
		const char *instead;
		size_t n;

		if (*s == '\\')
			n = (size_t)(esc_read(s + 1, &e) - s);
		else
			n = rune(s, &e.cp);
		if (o->roff && (instead = roff_instead(o->roff, s, n))) {
			struct roff *r = o->roff;

			o->roff = NULL;
			o->glue = true;
			words(o, instead);
			o->roff = r;
			s += n;
			continue;
		}
		s += n;
		if (e.kind == E_ABOVE) {	/* the next one covers it */
			n = *s == '\\' ? (size_t)(esc_read(s + 1, &e) - s) : rune(s, &c);
			if (*s && s[n] && s[n] != ' ')
				s += n;
			continue;
		}
		if (e.kind == E_FONT) {
			out_font(o, e.n);
			continue;
		}
		if (e.kind == E_GLUE) {
			if (!*s)
				o->glue = true;
			continue;
		}
		if (e.kind == E_LEFT_OUT)
			o->hidden = e.n;
		if (o->hidden)
			continue;
		if (e.kind == E_CHAR && e.cp == ' ' && !h.font) {
			addc(&o->buf, ' ');
			continue;
		}
		inline_begins(o);
		if (e.kind == E_CHAR)
			character(&o->buf, e.cp);
		else if (e.kind == E_BLANK)
			adds(&o->buf, "&nbsp;");
		else if (e.kind == E_MOVE && !e.from_left)
			while (e.n-- > 0)
				adds(&o->buf, h.kind == LITERAL ? " " : "&nbsp;");
		else if (e.kind == E_MOVE)
			addc(&o->buf, ' ');
		else if (e.kind == E_LINE)
			while (e.n-- > 0)
				character(&o->buf, e.cp);
		else if (e.kind == E_LAST && e.len) {
			const char *a = e.arg, *last = a;
			struct esc in = { .kind = E_CHAR };

			while (a < e.arg + e.len) {
				last = a;
				in.kind = E_CHAR;
				a += *a == '\\' ? (size_t)(esc_read(a + 1, &in) - a) :
				    rune(a, &in.cp);
			}
			(void)last;
			if (in.kind == E_CHAR)
				character(&o->buf, in.cp);
		}
	}
}

/* The text of what's in b from a place on, without tags, for where links lead */
static char *
id_of(const struct buf *b, size_t from)
{
	struct buf id = { 0 };
	bool tag = false;
	size_t n;

	for (size_t i = from; i < b->n; i++) {
		char c = b->s[i];

		if (c == '<' || c == '>')
			tag = c == '<';
		else if (!tag)
			addc(&id, c == ' ' || c == '\n' || c == '"' ? '_' : c);
	}
	add(&id, "", 0);
	/* Every one is there only once. */
	n = id.n;
	for (int i = 2; i < 100; i++) {
		struct buf look = { 0 };
		bool had;

		adds(&look, "\n");
		adds(&look, id.s);
		adds(&look, "\n");
		add(&h.ids, "", 0);
		had = strstr(h.ids.s, look.s);
		if (!had)
			adds(&h.ids, look.s);
		free(look.s);
		if (!had)
			break;
		id.n = n;
		addc(&id, '_');
		addc(&id, (char)('0' + i / 10));
		addc(&id, (char)('0' + i % 10));
		add(&id, "", 0);
	}
	return id.s;
}

static void
heading(struct out *o, int level, bool begins)
{
	const char *tag;
	char *title, *id, s[16];

	if (begins) {
		tag = level == 1 ? "h1" : "h2";
		newline(o);
		while (h.deep > 1)
			end(o);
		para_ends(o);
		o->left = o->indent;
		o->font = o->font_before = ROMAN;
		o->once = -1;
		begin(o, tag, o->left, true, "");
		h.heading = o->buf.n;
		o->glue = true;
		return;
	}
	inline_ends(o);
	tag = top()->tag;
	if (*tag != 'h')
		return;
	title = copy(o->buf.s + h.heading, o->buf.n - h.heading);
	id = id_of(&o->buf, h.heading);
	o->buf.n = h.heading - 1;
	adds(&o->buf, " id=\"");
	adds(&o->buf, id);
	adds(&o->buf, "\"><a href=\"#");
	adds(&o->buf, id);
	adds(&o->buf, "\">");
	adds(&o->buf, title);
	adds(&o->buf, "</a>");
	snprintf(s, sizeof(s), "<li class=\"%s\">", tag);
	adds(&h.toc, s);
	adds(&h.toc, "<a href=\"#");
	adds(&h.toc, id);
	adds(&h.toc, "\">");
	adds(&h.toc, title);
	adds(&h.toc, "</a></li>\n");
	free(title);
	free(id);
	end(o);
	o->font = o->font_before = ROMAN;
	o->fresh = o->glue = true;
}

/* How -O man= and includes= say what links look like: %N is the name, %S the section. */
static char *
link_to(const char *format, const char *name, const char *section)
{
	struct buf b = { 0 };

	for (; *format && *format != ';'; format++) {
		if (*format == '%' && format[1]) {
			format++;
			if (*format == 'N' || *format == 'I')
				adds(&b, name);
			else if (*format == 'S')
				adds(&b, section);
			else
				addc(&b, *format);
		} else {
			addc(&b, *format);
		}
	}
	add(&b, "", 0);
	return b.s;
}

static void
span(struct out *o, const char *what, const char *to)
{
	struct buf b = { 0 };
	char *uri = NULL;

	if (!what) {
		if (h.spans && --h.spans < DEEP) {
			if (h.link == h.spans)
				inline_ends(o);
			free(h.to[h.spans]);
			h.to[h.spans] = NULL;
		}
		return;
	}
	if (to) {
		as_plain(o, to, &b);
		if (!strcmp(what, "Xr")) {
			char *section = strrchr(b.s, '(');

			if (section && o->href_man) {
				*section++ = '\0';
				section[strcspn(section, ")")] = '\0';
				uri = link_to(o->href_man, b.s, section);
			}
		} else if (!strcmp(what, "In")) {
			if (o->href_include)
				uri = link_to(o->href_include, b.s, "");
		} else if (!strncmp(b.s, "https:", 6) || !strncmp(b.s, "http:", 5) ||
		    !strncmp(b.s, "ftp:", 4) || !strncmp(b.s, "mailto:", 7)) {
			uri = copy(b.s, b.n);
		} else if (strchr(b.s, '@') && !strchr(b.s, ':')) {
			uri = grab(b.n + 8, 1);
			snprintf(uri, b.n + 8, "mailto:%s", b.s);
		}
		free(b.s);
	}
	if (h.spans < DEEP)
		h.to[h.spans] = uri;
	else
		free(uri);
	h.spans++;
}

static void
block(struct out *o, int kind, int n, bool begins)
{
	if (begins && (kind == BLOCK_NAME || kind == BLOCK_HANG) && o->once < 0 && !h.text)
		o->once = o->left;
	if (kind != BLOCK_NAME && kind != BLOCK_HANG)
		newline(o);
	o->left += n;
}

static void
list(struct out *o, struct list *l, int what)
{
	const char *tag = l->kind == LIST_COLUMN ? "table" : l->kind == LIST_NUMBER ? "ol" :
	    l->kind == LIST_ITEM || l->kind == LIST_MARK ? "ul" : "dl";
	char s[100];
	bool dash;
	int in;

	switch (what) {
	case AT_START:
		newline(o);
		make_room(o);
		o->left += l->offset;
		l->left = o->left;
		in = l->left - top()->left;
		dash = l->kind == LIST_MARK && strcmp(l->mark, "\\(bu");
		snprintf(s, sizeof(s), " class=\"%s%s\"", h.gap ? "" : "t ", dash ? "d" : "");
		if (h.gap && !dash)
			*s = '\0';
		if (in > 0)
			snprintf(s + strlen(s), sizeof(s) - strlen(s), " style=\"margin-left: %dch;%s\"",
			    in, l->kind == LIST_ITEM ? " list-style: none; padding: 0;" : "");
		else if (l->kind == LIST_ITEM)
			snprintf(s + strlen(s), sizeof(s) - strlen(s),
			    " style=\"list-style: none; padding: 0;\"");
		begin(o, tag, l->left, false, s);
		break;
	case AT_ITEM: {
		int gap = h.gap;

		newline(o);
		l->items++;
		l->cell = 0;
		if (l->kind == LIST_COLUMN) {
			end_to(o, tag, "tr", "tr");
			begin(o, "tr", l->left, false, "");
		} else if (*tag == 'd') {
			end_to(o, tag, "dd", "dt");
			begin(o, "dt", l->left, true, gap ? "" : " class=\"t\"");
		} else {
			end_to(o, tag, "li", "li");
			o->left = l->left + l->width;
			begin(o, "li", o->left, false, gap ? "" : " class=\"t\"");
		}
		o->glue = true;
		break;
	}
	case AT_BODY:
		if (l->kind == LIST_ITEM || l->kind == LIST_MARK || l->kind == LIST_NUMBER ||
		    l->kind == LIST_COLUMN)
			break;
		end_to(o, tag, "dt", "dt");
		o->left = l->left + l->width;
		snprintf(s, sizeof(s), " style=\"margin-left: %dch;\"", l->width);
		begin(o, "dd", o->left, false, l->width && l->width != 8 ? s : "");
		o->glue = true;
		o->sentence = false;
		break;
	case AT_CELL:
		end_to(o, "tr", "td", "td");
		o->left = l->left;
		begin(o, "td", o->left, true, "");
		l->cell++;
		o->glue = true;
		break;
	case AT_END:
		newline(o);
		end_to(o, "main", tag, tag);
		o->left = l->left - l->offset;
		break;
	}
}

static void
put_table(struct out *o, struct table *t)
{
	int font = o->font, before = o->font_before;
	bool as_is = o->as_is, below = false;

	newline(o);
	make_room(o);
	begin(o, "table", o->left, false, t->frame || t->every ? " class=\"f\"" :
	    t->centred ? " style=\"margin: 0 auto;\"" : "");
	for (int i = 0; i < t->rows; i++) {
		struct trow *r = &t->row[i];
		bool only_lines = !r->rule;

		for (int c = 0; c < t->columns; c++)
			only_lines &= r->cell && (r->cell[c].kind == CELL_LINE ||
			    r->cell[c].kind == CELL_DOUBLE);
		if (r->rule || only_lines) {
			below = true;
			continue;
		}
		begin(o, "tr", o->left, false, below ? " class=\"l\"" : "");
		below = false;
		for (int c = 0; c < t->columns; c++) {
			struct tcell *cell = &r->cell[c];
			char s[80] = "";
			int wide = 1;

			if (cell->kind == CELL_ACROSS && c)
				continue;
			while (c + wide < t->columns && r->cell[c + wide].kind == CELL_ACROSS)
				wide++;
			if (wide > 1)
				snprintf(s, sizeof(s), " colspan=\"%d\"", wide);
			if (cell->bar || cell->kind == CELL_CENTRE || cell->kind == CELL_RIGHT ||
			    cell->kind == CELL_NUMBER)
				snprintf(s + strlen(s), sizeof(s) - strlen(s), " class=\"%s%s\"",
				    cell->bar ? "b " : "", cell->kind == CELL_CENTRE ? "c" :
				    cell->kind == CELL_LEFT ? "" : "r");
			begin(o, "td", o->left, true, s);
			o->font = o->font_before = cell->font;
			o->glue = true;
			o->as_is = false;
			if (cell->text && cell->kind != CELL_DOWN)
				words(o, cell->text);
			inline_ends(o);
			end(o);
		}
		end(o);
	}
	end(o);
	o->font = font;
	o->font_before = before;
	o->as_is = as_is;
	o->glue = true;
}

static void
three(struct out *o, const char *tag, const char *a, const char *b, const char *c)
{
	const char *const s[] = { a, b, c };

	addc(&o->buf, '<');
	adds(&o->buf, tag);
	addc(&o->buf, '>');
	for (int i = 0; i < 3; i++) {
		struct buf p = { 0 };

		as_plain(o, s[i], &p);
		adds(&o->buf, "<span>");
		quoted(&o->buf, p.s);
		adds(&o->buf, "</span>\n");
		free(p.s);
	}
	adds(&o->buf, "</");
	adds(&o->buf, tag);
	adds(&o->buf, ">\n");
}

static void
start(struct out *o, const char *title, const char *volume)
{
	struct buf p = { 0 };

	memset(&h, 0, sizeof(h));
	h.link = -1;
	o->once = o->tocol = -1;
	o->left = o->indent;
	o->right = o->width;
	o->fresh = false;
	o->glue = true;
	if (!o->fragment) {
		adds(&o->buf, "<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"utf-8\">\n"
		    "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
		    "<title>");
		as_plain(o, title, &p);
		quoted(&o->buf, p.s);
		free(p.s);
		adds(&o->buf, "</title>\n");
		if (o->css) {
			adds(&o->buf, "<link rel=\"stylesheet\" href=\"");
			quoted(&o->buf, o->css);
			adds(&o->buf, "\">\n");
		} else {
			adds(&o->buf, "<style>\n");
			adds(&o->buf, style);
			adds(&o->buf, "</style>\n");
		}
		adds(&o->buf, "</head>\n<body>\n");
	}
	three(o, "header", title, volume, title);
	h.contents = o->buf.n;
	begin(o, "main", o->left, false, "");
}

static void
finish(struct out *o, const char *left, const char *middle, const char *right)
{
	newline(o);
	h.too_deep = 0;
	while (h.deep)
		end(o);
	three(o, "footer", left, middle, right);
	if (!o->fragment)
		adds(&o->buf, "</body>\n</html>\n");
	if (o->toc && h.toc.n) {
		char *rest = copy(o->buf.s + h.contents, o->buf.n - h.contents);

		o->buf.n = h.contents;
		adds(&o->buf, "<nav><ul>\n");
		add(&o->buf, h.toc.s, h.toc.n);
		adds(&o->buf, "</ul></nav>\n");
		adds(&o->buf, rest);
		free(rest);
	}
	for (int i = 0; i < DEEP; i++)
		free(h.to[i]);
	free(h.ids.s);
	free(h.toc.s);
	memset(&h, 0, sizeof(h));
}

const struct out_to html = {
	.start = start, .finish = finish, .heading = heading, .words = words,
	.newline = newline, .line = line, .space = space, .span = span, .block = block,
	.list = list, .table = put_table,
};
