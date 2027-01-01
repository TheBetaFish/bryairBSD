/* SPDX-License-Identifier: 0BSD */
#include "base.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void
no_memory(void)
{
	fputs("out of memory\n", stderr);
	abort();
}

void *
xmalloc(size_t n)
{
	void *p = malloc(n > 0 ? n : 1);

	if (p == NULL)
		no_memory();
	return p;
}

void *
xcalloc(size_t n, size_t size)
{
	void *p = calloc(n > 0 ? n : 1, size > 0 ? size : 1);

	if (p == NULL)
		no_memory();
	return p;
}

void *
xrealloc(void *old, size_t n)
{
	void *p = realloc(old, n > 0 ? n : 1);

	if (p == NULL)
		no_memory();
	return p;
}

char *
xstrndup(const char *s, size_t n)
{
	char *p = xmalloc(n + 1);

	memcpy(p, s, n);
	p[n] = '\0';
	return p;
}

char *
xstrdup(const char *s)
{
	return xstrndup(s, strlen(s));
}

char *
xprintf(const char *fmt, ...)
{
	va_list ap;
	char *p;
	int n;

	va_start(ap, fmt);
	n = vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	p = xmalloc((size_t)n + 1);
	va_start(ap, fmt);
	vsnprintf(p, (size_t)n + 1, fmt, ap);
	va_end(ap);
	return p;
}

/* ---- Arenas ---- */

struct arena_part {
	struct arena_part *next;
	size_t used, room;
	_Alignas(16) char data[];
};

void *
arena_get(struct arena *a, size_t n)
{
	struct arena_part *p = a->part;
	void *r;

	n = (n + 15) & ~(size_t)15;
	if (p == NULL || p->room - p->used < n) {
		size_t room = n > 65536 - sizeof(*p) ? n : 65536 - sizeof(*p);
		struct arena_part *q = xcalloc(1, sizeof(*q) + room);

		q->room = room;
		a->total += room;
		/* A big one goes behind, so that what's left here is used. */
		if (p != NULL && room == n) {
			q->next = p->next;
			p->next = q;
		} else {
			q->next = p;
			a->part = q;
		}
		p = q;
	}
	r = p->data + p->used;
	p->used += n;
	return r;
}

char *
arena_text(struct arena *a, const char *s, size_t n)
{
	char *p = arena_get(a, n + 1);

	memcpy(p, s, n);
	return p;
}

void
arena_free(struct arena *a)
{
	struct arena_part *p = a->part, *next;

	for (; p != NULL; p = next) {
		next = p->next;
		free(p);
	}
	a->part = NULL;
	a->total = 0;
}

/* ---- Growing text ---- */

void
buf_add(struct buf *b, const void *data, size_t n)
{
	if (b->room - b->n <= n) {
		size_t room = b->room * 2;

		if (room < b->n + n + 1)
			room = b->n + n + 64;
		b->p = xrealloc(b->p, room);
		b->room = room;
	}
	if (n > 0)
		memcpy(b->p + b->n, data, n);
	b->n += n;
	b->p[b->n] = '\0';
}

void
buf_str(struct buf *b, const char *s)
{
	buf_add(b, s, strlen(s));
}

void
buf_char(struct buf *b, char c)
{
	buf_add(b, &c, 1);
}

void
buf_utf8(struct buf *b, uint32_t c)
{
	char s[4];
	int n;

	if (c == 0 || c > 0x10ffff || (c >= 0xd800 && c < 0xe000))
		c = 0xfffd;
	if (c < 0x80) {
		s[0] = (char)c;
		n = 1;
	} else if (c < 0x800) {
		s[0] = (char)(0xc0 | c >> 6);
		s[1] = (char)(0x80 | (c & 63));
		n = 2;
	} else if (c < 0x10000) {
		s[0] = (char)(0xe0 | c >> 12);
		s[1] = (char)(0x80 | (c >> 6 & 63));
		s[2] = (char)(0x80 | (c & 63));
		n = 3;
	} else {
		s[0] = (char)(0xf0 | c >> 18);
		s[1] = (char)(0x80 | (c >> 12 & 63));
		s[2] = (char)(0x80 | (c >> 6 & 63));
		s[3] = (char)(0x80 | (c & 63));
		n = 4;
	}
	buf_add(b, s, n);
}

void
buf_printf(struct buf *b, const char *fmt, ...)
{
	va_list ap;
	char *p;
	int n;

	va_start(ap, fmt);
	n = vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	p = xmalloc((size_t)n + 1);
	va_start(ap, fmt);
	vsnprintf(p, (size_t)n + 1, fmt, ap);
	va_end(ap);
	buf_add(b, p, (size_t)n);
	free(p);
}

void
buf_free(struct buf *b)
{
	free(b->p);
	*b = (struct buf){ 0 };
}

/* ---- Text ---- */

int
hex_digit(int c)
{
	return is_digit(c) ? c - '0' : lower(c) >= 'a' && lower(c) <= 'f' ?
	    lower(c) - 'a' + 10 : -1;
}

bool
same(const char *a, const char *b)
{
	for (; *a != '\0' && lower(*a) == lower(*b); a++, b++)
		;
	return *a == '\0' && *b == '\0';
}

bool
same_n(const char *a, size_t n, const char *b)
{
	size_t i;

	for (i = 0; i < n; i++)
		if (b[i] == '\0' || lower(a[i]) != lower(b[i]))
			return false;
	return b[n] == '\0';
}

bool
starts(const char *s, const char *with)
{
	for (; *with != '\0'; s++, with++)
		if (lower(*s) != lower(*with))
			return false;
	return true;
}

const char *
find_in(const char *s, const char *what)
{
	for (; *s != '\0'; s++)
		if (starts(s, what))
			return s;
	return *what == '\0' ? s : NULL;
}

struct word {
	struct word *next;
	uint32_t hash;
	size_t n;
	char s[];
};

static struct word **words;
static size_t nwords, words_room;

const char *
intern(const char *s, size_t n)
{
	uint32_t hash = 2166136261u;
	struct word *w, *next;
	size_t i;

	for (i = 0; i < n; i++)
		hash = (hash ^ (uint8_t)s[i]) * 16777619u;
	if (words_room > 0)
		for (w = words[hash & (words_room - 1)]; w != NULL;
		    w = w->next)
			if (w->hash == hash && w->n == n &&
			    memcmp(w->s, s, n) == 0)
				return w->s;
	if (nwords >= words_room) {
		size_t room = words_room > 0 ? words_room * 2 : 4096;
		struct word **more = xcalloc(room, sizeof(*more));

		for (i = 0; i < words_room; i++)
			for (w = words[i]; w != NULL; w = next) {
				next = w->next;
				w->next = more[w->hash & (room - 1)];
				more[w->hash & (room - 1)] = w;
			}
		free(words);
		words = more;
		words_room = room;
	}
	w = xmalloc(sizeof(*w) + n + 1);
	w->hash = hash;
	w->n = n;
	memcpy(w->s, s, n);
	w->s[n] = '\0';
	w->next = words[hash & (words_room - 1)];
	words[hash & (words_room - 1)] = w;
	nwords++;
	return w->s;
}

const char *
intern_lower(const char *s, size_t n)
{
	char small[64] = "", *p = n < sizeof(small) ? small : xmalloc(n + 1);
	const char *r;
	size_t i;

	for (i = 0; i < n; i++)
		p[i] = (char)lower(s[i]);
	r = intern(p, n);
	if (p != small)
		free(p);
	return r;
}

uint32_t
utf8_get(const char **s, const char *end)
{
	const uint8_t *p = (const uint8_t *)*s;
	size_t left = (size_t)(end - *s), i, n;
	uint32_t c;

	if (left == 0)
		return 0;
	c = p[0];
	if (c < 0x80) {
		*s += 1;
		return c;
	}
	n = c >= 0xf0 && c < 0xf5 ? 4 : c >= 0xe0 && c < 0xf0 ? 3 :
	    c >= 0xc2 && c < 0xe0 ? 2 : 0;
	if (n == 0 || n > left) {
		*s += 1;
		return 0xfffd;
	}
	c &= 0xff >> (n + 1);
	for (i = 1; i < n; i++) {
		if ((p[i] & 0xc0) != 0x80) {
			*s += i;
			return 0xfffd;
		}
		c = c << 6 | (p[i] & 63);
	}
	*s += n;
	if ((n == 3 && c < 0x800) || (n == 4 && (c < 0x10000 || c > 0x10ffff)) ||
	    (c >= 0xd800 && c < 0xe000))
		return 0xfffd;
	return c;
}

bool
utf8_valid(const char *s, size_t n)
{
	const char *end = s + n, *was;

	while (s < end) {
		if ((uint8_t)*s < 0x80) {
			s++;
			continue;
		}
		was = s;
		/* U+FFFD itself takes three bytes. */
		if (utf8_get(&s, end) == 0xfffd && (s - was != 3 ||
		    memcmp(was, "\xef\xbf\xbd", 3) != 0))
			return false;
	}
	return true;
}

int64_t
now_ms(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
