/* SPDX-License-Identifier: 0BSD */
/* Memory, text and addresses: what everything else is built on. */
#ifndef BASE_H
#define BASE_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

#define VERSION "0.01"
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

/* These end the program when there's no memory left. */
void *xmalloc(size_t n);
void *xcalloc(size_t n, size_t size);
void *xrealloc(void *p, size_t n);
char *xstrdup(const char *s);
char *xstrndup(const char *s, size_t n);
char *xprintf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* Memory that's all given back at once. It starts out as zeros. */
struct arena {
	struct arena_part *part;
	size_t total;
};
void *arena_get(struct arena *a, size_t n);
char *arena_text(struct arena *a, const char *s, size_t n);
void arena_free(struct arena *a);

/* Bytes that grow. There's always a zero after the last one. */
struct buf {
	char *p;
	size_t n, room;
};
void buf_add(struct buf *b, const void *data, size_t n);
void buf_str(struct buf *b, const char *s);
void buf_char(struct buf *b, char c);
void buf_utf8(struct buf *b, uint32_t ch);
void buf_printf(struct buf *b, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));
void buf_free(struct buf *b);

static inline bool
is_space(int c)
{
	return c == ' ' || c == '\n' || c == '\t' || c == '\r' || c == '\f';
}

static inline int
lower(int c)
{
	return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

static inline bool
is_digit(int c)
{
	return c >= '0' && c <= '9';
}

static inline bool
is_alpha(int c)
{
	return lower(c) >= 'a' && lower(c) <= 'z';
}

int hex_digit(int c);			/* -1 if it isn't one */
bool same(const char *a, const char *b);	/* but for A and a */
bool same_n(const char *a, size_t n, const char *b);
bool starts(const char *s, const char *with);	/* but for A and a */
const char *find_in(const char *s, const char *what);	/* but for A and a */
/* The same text always gives the same pointer. Only for the main thread. */
const char *intern(const char *s, size_t n);
const char *intern_lower(const char *s, size_t n);

/* The next character. It never goes past the end, nor past a zero. */
uint32_t utf8_get(const char **s, const char *end);
bool utf8_valid(const char *s, size_t n);

int64_t now_ms(void);

/* ---- Addresses ---- */
struct url {
	char scheme[16];
	char host[256];			/* in lower case, without [] */
	int port;
	const char *path;		/* with the ?query, into the original */
	size_t path_len;
	const char *frag;		/* after the #, or NULL */
};
bool url_split(const char *url, struct url *u);
/* The full address that a link stands for, or NULL if it makes no sense. The
 * caller frees it. */
char *url_join(const char *base, const char *link);
/* What's typed by the user: an address, or words to search for. */
char *url_typed(const char *text);
bool url_same_page(const char *a, const char *b);	/* but for the #part */
/* "https://a.test:8080", which is what scripts are bound to; or "null". The
 * caller frees it. */
char *url_origin(const char *url);
bool url_same_origin(const char *a, const char *b);	/* never for "null" */
void url_escape(struct buf *b, const char *s, size_t n, bool form);
time_t date_read(const char *s);	/* like in a header, or 0 */
char *url_unescape(const char *s, size_t n, size_t *len);

/* ---- Compression ---- */
enum { INFLATE_RAW, INFLATE_ZLIB, INFLATE_GZIP };
/* What could be read is added to out, even if it returns false. */
bool inflate(const uint8_t *in, size_t n, int kind, struct buf *out,
    size_t most);
/* For gzip that comes bit by bit. What's in out has to stay there: its last
 * 32 KB at least. False if it's broken, or if out would have more than most. */
struct gunzip *gunzip_new(void);
bool gunzip_more(struct gunzip *g, const void *in, size_t n, struct buf *out,
    size_t most);
bool gunzip_done(const struct gunzip *g);	/* that was the end */
void gunzip_free(struct gunzip *g);

#endif
