/* SPDX-License-Identifier: 0BSD */
/* What gzip, web servers and PNG pictures compress with, from RFC 1950, 1951
 * and 1952. */
#include "base.h"

#include <stdlib.h>
#include <string.h>

struct bits {
	const uint8_t *in, *end;
	uint64_t hold;
	int count;
	int beyond;			/* bits that weren't there */
};

enum { QUICK = 9 };

struct code {
	uint16_t count[16];		/* codes of each length */
	uint16_t symbol[288];		/* in the order of their codes */
	uint16_t quick[1 << QUICK];	/* symbol << 4 | length, or 0 */
};

static void
more(struct bits *b)
{
	while (b->count <= 48) {
		if (b->in < b->end)
			b->hold |= (uint64_t)*b->in++ << b->count;
		else
			b->beyond += 8;
		b->count += 8;
	}
}

static unsigned
get(struct bits *b, int n)
{
	unsigned v;

	if (b->count < n)
		more(b);
	v = (unsigned)(b->hold & ((1u << n) - 1));
	b->hold >>= n;
	b->count -= n;
	return v;
}

/* It has read further than there is. */
static bool
over(const struct bits *b)
{
	return b->beyond > b->count;
}

static bool
code_make(struct code *c, const uint8_t *length, int n)
{
	uint16_t offset[17] = { 0 };
	int i, k, left = 1, code = 0, index = 0, len;

	memset(c, 0, sizeof(*c));
	for (i = 0; i < n; i++)
		c->count[length[i]]++;
	c->count[0] = 0;
	for (i = 1; i < 16; i++) {
		left = left * 2 - c->count[i];
		if (left < 0)
			return false;
		offset[i + 1] = offset[i] + c->count[i];
	}
	for (i = 0; i < n; i++)
		if (length[i] != 0)
			c->symbol[offset[length[i]]++] = (uint16_t)i;
	for (len = 1; len <= QUICK; len++, code <<= 1)
		for (i = 0; i < c->count[len]; i++, code++, index++) {
			int back = 0;

			for (k = 0; k < len; k++)
				back |= (code >> k & 1) << (len - 1 - k);
			for (; back < 1 << QUICK; back += 1 << len)
				c->quick[back] = (uint16_t)(c->symbol[index] <<
				    4 | len);
		}
	return true;
}

static int
code_get(const struct code *c, struct bits *b)
{
	int code = 0, first = 0, index = 0, len;
	unsigned q;

	if (b->count < 16)
		more(b);
	q = c->quick[b->hold & ((1 << QUICK) - 1)];
	if (q != 0) {
		b->hold >>= q & 15;
		b->count -= (int)(q & 15);
		return (int)(q >> 4);
	}
	for (len = 1; len < 16; len++) {
		code |= (int)get(b, 1);
		if (code - first < c->count[len])
			return c->symbol[index + code - first];
		index += c->count[len];
		first = (first + c->count[len]) << 1;
		code <<= 1;
	}
	return -1;
}

static bool
codes_read(struct bits *b, struct code *lit, struct code *dist)
{
	static const uint8_t order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11,
	    4, 12, 3, 13, 2, 14, 1, 15 };
	uint8_t length[320] = { 0 };
	int nlit = (int)get(b, 5) + 257, ndist = (int)get(b, 5) + 1;
	int ncode = (int)get(b, 4) + 4, i, n;

	if (nlit > 286 || ndist > 30)
		return false;
	for (i = 0; i < ncode; i++)
		length[order[i]] = (uint8_t)get(b, 3);
	if (!code_make(lit, length, 19))
		return false;
	memset(length, 0, sizeof(length));
	for (i = 0; i < nlit + ndist;) {
		int sym = code_get(lit, b);
		uint8_t value = 0;

		if (sym < 0 || over(b))
			return false;
		if (sym < 16) {
			length[i++] = (uint8_t)sym;
			continue;
		}
		if (sym == 16) {
			if (i == 0)
				return false;
			value = length[i - 1];
			n = 3 + (int)get(b, 2);
		} else
			n = sym == 17 ? 3 + (int)get(b, 3) :
			    11 + (int)get(b, 7);
		if (i + n > nlit + ndist)
			return false;
		while (n-- > 0)
			length[i++] = value;
	}
	return code_make(dist, length + nlit, ndist) &&
	    code_make(lit, length, nlit);
}

/* What's left to do: it can go on when more has come. */
struct inflate {
	struct bits b;
	struct code lit, dist;
	bool inside;			/* of a block */
	bool last;			/* and that's the last one */
};

enum how { BROKEN, MORE, DONE };

static const uint16_t len_base[] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17,
    19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
static const uint8_t len_extra[] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2,
    2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
static const uint16_t dist_base[] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49,
    65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145,
    8193, 12289, 16385, 24577 };

/* The start of a block; or all of it, if it isn't compressed */
static enum how
block_begin(struct inflate *z, struct buf *out, size_t most)
{
	struct bits *b = &z->b;
	uint8_t length[288];
	size_t n;
	int i;

	z->last = get(b, 1);
	switch (get(b, 2)) {
	case 0:
		/* Back to whole bytes, and give back those not used. */
		get(b, b->count & 7);
		while (b->count >= 8) {
			if (b->beyond >= 8)
				b->beyond -= 8;
			else
				b->in--;
			b->count -= 8;
		}
		b->hold = 0;
		b->count = 0;
		if (b->beyond > 0 || b->end - b->in < 4)
			return MORE;
		n = b->in[0] | (size_t)b->in[1] << 8;
		if (most - out->n < n)
			return BROKEN;
		if ((size_t)(b->end - b->in) - 4 < n)
			return MORE;
		buf_add(out, b->in + 4, n);
		b->in += 4 + n;
		return DONE;
	case 1:
		for (i = 0; i < 288; i++)
			length[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
		code_make(&z->lit, length, 288);
		memset(length, 5, 30);
		code_make(&z->dist, length, 30);
		break;
	case 2:
		if (!codes_read(b, &z->lit, &z->dist))
			return over(b) ? MORE : BROKEN;
		break;
	default:
		return over(b) ? MORE : BROKEN;
	}
	if (over(b))
		return MORE;
	z->inside = true;
	return DONE;
}

/* What's inside of it, as far as it goes */
static enum how
block_rest(struct inflate *z, struct bits *safe, struct buf *out, size_t start,
    size_t most)
{
	struct bits *b = &z->b;

	for (;;) {
		int sym;
		size_t back, n, k;

		*safe = *b;
		sym = code_get(&z->lit, b);
		if (over(b))
			return MORE;
		if (sym < 0)
			return BROKEN;
		if (sym == 256)
			break;
		if (sym < 256) {
			if (out->n == most)
				return BROKEN;
			if (out->room - out->n > 1)
				out->p[out->n++] = (char)sym;
			else
				buf_char(out, (char)sym);
			continue;
		}
		sym -= 257;
		if (sym > 28)
			return BROKEN;
		n = len_base[sym] + get(b, len_extra[sym]);
		sym = code_get(&z->dist, b);
		if (sym < 0 || sym > 29)
			return over(b) ? MORE : BROKEN;
		back = dist_base[sym] + get(b, sym < 2 ? 0 : sym / 2 - 1);
		if (over(b))
			return MORE;
		if (back > out->n - start || most - out->n < n)
			return BROKEN;
		if (out->room - out->n <= n) {
			static const char zeros[258];
			size_t was = out->n;

			buf_add(out, zeros, n);
			out->n = was;
		}
		for (k = 0; k < n; k++)
			out->p[out->n + k] = out->p[out->n + k - back];
		out->n += n;
	}
	z->inside = false;
	return DONE;
}

/* After MORE, all is as it was before what couldn't be read whole. */
static enum how
blocks(struct inflate *z, struct buf *out, size_t start, size_t most)
{
	most = most > SIZE_MAX - start ? SIZE_MAX : start + most;
	for (;;) {
		struct bits safe = z->b;
		enum how how = z->inside ? DONE : block_begin(z, out, most);

		if (how == DONE && z->inside)
			how = block_rest(z, &safe, out, start, most);
		if (how == MORE) {
			/* Those that weren't there are the last of them. */
			safe.count -= safe.beyond;
			safe.beyond = 0;
			z->b = safe;
		}
		if (how != DONE || z->last)
			return how;
	}
}

/* Where the data begins after gzip's header; 0 if it isn't one, or SIZE_MAX if
 * there has to be more to say. */
static size_t
gzip_head(const uint8_t *in, size_t n)
{
	size_t at = 10;

	if ((n > 0 && in[0] != 31) || (n > 1 && in[1] != 139) || (n > 2 &&
	    in[2] != 8))
		return 0;
	if (n < 12)
		return SIZE_MAX;
	if (in[3] & 4)
		at += 2 + (size_t)(in[10] | in[11] << 8);
	if (in[3] & 8) {
		while (at < n && in[at] != 0)
			at++;
		at++;
	}
	if (in[3] & 16) {
		while (at < n && in[at] != 0)
			at++;
		at++;
	}
	if (in[3] & 2)
		at += 2;
	return at < n ? at : SIZE_MAX;
}

bool
inflate(const uint8_t *in, size_t n, int kind, struct buf *out, size_t most)
{
	struct inflate z = { .b = { .in = in, .end = in + n } };
	bool ok;

	buf_add(out, "", 0);
	if (kind == INFLATE_ZLIB) {
		if (n < 2 || (in[0] & 15) != 8 ||
		    (in[0] << 8 | in[1]) % 31 != 0 || (in[1] & 32) != 0)
			return false;
		z.b.in += 2;
	} else if (kind == INFLATE_GZIP) {
		size_t at = gzip_head(in, n);

		if (at == 0 || at == SIZE_MAX)
			return false;
		z.b.in += at;
	}
	ok = blocks(&z, out, out->n, most) == DONE;
	out->p[out->n] = '\0';
	return ok;
}

/* ---- The same, bit by bit ---- */

struct gunzip {
	struct inflate z;
	struct buf in;
	size_t at;			/* what's before was used */
	bool begun, done;
};

struct gunzip *
gunzip_new(void)
{
	return xcalloc(1, sizeof(struct gunzip));
}

void
gunzip_free(struct gunzip *g)
{
	if (g != NULL)
		buf_free(&g->in);
	free(g);
}

bool
gunzip_done(const struct gunzip *g)
{
	return g->done;
}

bool
gunzip_more(struct gunzip *g, const void *in, size_t n, struct buf *out,
    size_t most)
{
	const uint8_t *p;
	size_t back;
	enum how how;

	if (g->done || n == 0)
		return true;
	buf_add(&g->in, in, n);
	p = (const uint8_t *)g->in.p;
	if (!g->begun) {
		g->at = gzip_head(p, g->in.n);
		if (g->at == 0)
			return false;
		if (g->at == SIZE_MAX)
			return g->in.n < 1 << 18;
		g->begun = true;
	}
	g->z.b.in = p + g->at;
	g->z.b.end = p + g->in.n;
	buf_add(out, "", 0);
	how = blocks(&g->z, out, 0, most);
	g->done = how == DONE;
	g->at = (size_t)(g->z.b.in - p);
	/* Some of the last ones may be given back. */
	back = g->at < 8 ? g->at : 8;
	memmove(g->in.p, p + g->at - back, g->in.n - g->at + back);
	g->in.n -= g->at - back;
	g->at = back;
	return how != BROKEN;
}
