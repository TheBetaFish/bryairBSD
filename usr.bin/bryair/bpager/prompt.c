/* SPDX-License-Identifier: 0BSD */
/* Prompts as less(1) has them: "?f%f:standard input. ?e(end).%t" */
#include <stdio.h>

#include "pager.h"

static char *out;
static size_t out_len, out_cap;

static void
put(const char *s)
{
	size_t n = strlen(s);

	out = grow(out, &out_cap, out_len + n + 1, 1);
	memcpy(out + out_len, s, n + 1);
	out_len += n;
}

static void
put_number(bool known, uint64_t n)
{
	char buf[32];

	(void)snprintf(buf, sizeof(buf), "%ju", (uintmax_t)n);
	put(known ? buf : "?");
}

/* For the shell: in single quotes, if it has to be. */
char *
prompt_quote(const char *s)
{
	size_t n = strlen(s);
	char *p = malloc(4 * n + 3), *to = p;

	if (!p)
		return NULL;
	if (n && strspn(s, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
	    "0123456789/._-+,:@%") == n)
		return memcpy(p, s, n + 1);
	*to++ = '\'';
	for (; *s; s++) {
		if (*s == '\'') {
			memcpy(to, "'\\'", 3);
			to += 3;
		}
		*to++ = *s;
	}
	*to++ = '\'';
	*to = '\0';
	return p;
}

/* The line that a letter means: t is the top one, and so on. */
static bool
line_of(char c, struct line *l)
{
	int last = shown_count, i = 0;

	while (last && shown[last - 1].none)
		last--;
	switch (c) {
	case 't': break;
	case 'm': i = last / 2; break;
	case 'j': i = target_row(); break;
	default: i = last - 1;
	}
	if (i >= last)
		i = last - 1;
	if (i < 0)
		return false;
	*l = text_line(shown[i].line);
	if (c == 'B') {
		l->at += l->len + 1;
		if (l->at > text.size)
			l->at = text.size;
		l->len = 0;
	}
	return true;
}

static uint64_t
end_of(const struct line *l)
{
	uint64_t at = l->at + l->len + 1;

	return at < text.size ? at : text.size;
}

static const char *
last_part(const char *s)
{
	const char *p = strrchr(s, '/');

	return p ? p + 1 : s;
}

static int
longest(void)
{
	static struct shape s;
	int w = 0;

	for (int i = 0; i < shown_count && !shown[i].none; i++) {
		look_line(&s, shown[i].line);
		if (s.width > w)
			w = s.width;
	}
	return w;
}

char *
prompt_make(const char *s)
{
	int skip = 0;		/* Inside of a condition that isn't so. */
	int deep = 0;
	uint64_t page = (uint64_t)(term_rows > 2 ? term_rows - 1 : 1);
	bool from_pipe = !strcmp(name, "-");
	const char *next = name_now + 1 < name_count ? names[name_now + 1] : NULL;
	const char *editor;
	char one[2] = "", *quoted;

	out_len = 0;
	put("");
	for (; *s; s++) {
		struct line l = { 0 };
		bool yes = false, line = false;
		char c;

		if (*s == '?' && s[1]) {
			c = *++s;
			deep++;
			if (strchr("bdlpP", c) && s[1])
				line = line_of(*++s, &l);
			if (skip)
				continue;
			switch (c) {
			case 'a': yes = out_len > 0; break;
			case 'b': yes = line; break;
			case 'B': case 's': case 'L': case 'd': case 'D':
				yes = text.at_end;
				break;
			case 'p': case 'P': yes = line && text.at_end; break;
			case 'c': yes = shift > 0; break;
			case 'e': yes = end_visible; break;
			case 'f': yes = !from_pipe; break;
			case 'l': yes = line && opt.numbers != 1; break;
			case 'm': yes = name_count > 1; break;
			case 'n': yes = new_file; break;
			case 'Q': yes = shift + term_cols < longest(); break;
			case 'x': yes = next != NULL; break;
			}
			if (!yes)
				skip = deep;
			continue;
		}
		if (*s == ':' && deep) {
			if (!skip)
				skip = deep;
			else if (skip == deep)
				skip = 0;
			continue;
		}
		if (*s == '.' && deep) {
			if (skip == deep)
				skip = 0;
			deep--;
			continue;
		}
		if (*s == '\\' && s[1])
			s++;
		else if (*s == '%' && s[1]) {
			c = *++s;
			if (strchr("bdlpP", c) && s[1])
				line = line_of(*++s, &l);
			if (skip)
				continue;
			quoted = NULL;
			switch (c) {
			case 'b': put_number(line, end_of(&l)); break;
			case 'B': case 's': put_number(text.at_end, text.size); break;
			case 'c': put_number(true, (uint64_t)shift + 1); break;
			case 'C':
				put_number(true, (uint64_t)(shift + term_cols));
				break;
			case 'd':
				put_number(line, (l.number - 1) / page + 1);
				break;
			case 'D':
				put_number(text.at_end, (text.last - !!text.last) /
				    page + 1);
				break;
			case 'E':
				if (!(editor = getenv("VISUAL")) || !*editor)
					editor = getenv("EDITOR");
				put(editor && *editor ? editor : "bedit");
				break;
			case 'f': put(from_pipe ? "standard input" : name); break;
			case 'F': put(last_part(name)); break;
			case 'g': put(quoted = prompt_quote(name)); break;
			case 'G': put(quoted = prompt_quote(last_part(name))); break;
			case 'i': put_number(true, (uint64_t)name_now + 1); break;
			case 'l': put_number(line, l.number); break;
			case 'L': put_number(text.at_end, text.last); break;
			case 'm': put_number(true, (uint64_t)name_count); break;
			case 'p':
				put_number(line && text.at_end, text.size ?
				    end_of(&l) * 100 / text.size : 100);
				break;
			case 'P':
				put_number(line && text.at_end, text.last ?
				    l.number * 100 / text.last : 100);
				break;
			case 'Q': {
				int w = longest(), at = shift + term_cols;

				put_number(true, at >= w ? 100 : (uint64_t)at * 100 /
				    (uint64_t)w);
				break;
			}
			case 't':
				while (out_len && out[out_len - 1] == ' ')
					out[--out_len] = '\0';
				break;
			case 'T': put(opt.tag ? "tag" : "file"); break;
			case 'W': put_number(true, (uint64_t)longest()); break;
			case 'x': put(next ? next : ""); break;
			case 'y': put(quoted = prompt_quote(next ? next : "")); break;
			default:
				*one = c;
				put(one);
			}
			free(quoted);
			continue;
		}
		if (!skip) {
			*one = *s;
			put(one);
		}
	}
	return out;
}
