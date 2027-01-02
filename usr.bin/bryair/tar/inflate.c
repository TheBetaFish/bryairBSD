/* SPDX-License-Identifier: 0BSD */
/* What gzip and zip files are packed with: RFC 1951 and RFC 1952 */
#include <stdlib.h>

#include "bits.h"

enum { QUICK = 10, LONGEST = 15, WINDOW = 1 << 16, ROOM = WINDOW * 4 };

struct table {
	uint16_t quick[1 << QUICK];	/* symbol << 4 | length, or 0 */
	uint16_t count[LONGEST + 1];
	uint16_t symbol[288];
};

enum step { HEAD, STORED, CODED, END };

struct inflate {
	struct bits b;
	enum step step;
	bool last, big, gzip, any;
	uint32_t left;			/* Of a stored block */
	uint32_t crc, size;
	struct table letters, places;
	size_t at;
	uint8_t out[ROOM];
};

static const uint16_t length_base[31] = {
	3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59,
	67, 83, 99, 115, 131, 163, 195, 227, 258
};
static const uint8_t length_more[31] = {
	0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3,
	4, 4, 4, 4, 5, 5, 5, 5, 0
};

static bool
table_make(struct table *t, const uint8_t *length, int n)
{
	uint16_t at[LONGEST + 2] = { 0 };
	int left = 1, code = 0, used = 0;

	memset(t->count, 0, sizeof(t->count));
	memset(t->quick, 0, sizeof(t->quick));
	for (int i = 0; i < n; i++)
		t->count[length[i]]++;
	t->count[0] = 0;
	for (int len = 1; len <= LONGEST; len++) {
		used += t->count[len];
		left = left * 2 - t->count[len];
		if (left < 0)
			return false;
		at[len + 1] = (uint16_t)(at[len] + t->count[len]);
	}
	for (int i = 0; i < n; i++)
		if (length[i])
			t->symbol[at[length[i]]++] = (uint16_t)i;
	/* There may be a single code that's too short, or none, but nothing else. */
	if (left && used > 1)
		return false;
	for (int len = 1, k = 0; len <= QUICK; len++, code <<= 1)
		for (int i = 0; i < t->count[len]; i++, code++, k++) {
			int back = 0;

			for (int bit = 0; bit < len; bit++)
				back |= (code >> bit & 1) << (len - 1 - bit);
			for (; back < 1 << QUICK; back += 1 << len)
				t->quick[back] = (uint16_t)(t->symbol[k] << 4 | len);
		}
	return true;
}

/* There have to be 15 bits. */
static inline int
symbol(const struct table *t, struct bits *b)
{
	int q = t->quick[b->hold & ((1 << QUICK) - 1)], code = 0, first = 0, index = 0;
	uint64_t hold = b->hold;

	if (q) {
		b->hold >>= q & 15;
		b->n -= q & 15;
		return q >> 4;
	}
	for (int len = 1; len <= LONGEST; len++) {
		code |= (int)(hold & 1);
		hold >>= 1;
		if (code - first < t->count[len]) {
			b->hold = hold;
			b->n -= len;
			return t->symbol[index + code - first];
		}
		index += t->count[len];
		first = (first + t->count[len]) << 1;
		code <<= 1;
	}
	return -1;
}

static bool
head(struct inflate *z)
{
	static const uint8_t order[19] = {
		16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
	};
	uint8_t length[320] = { 0 };
	struct bits *b = &z->b;
	int letters, places, n;

	z->last = bits_get(b, 1);
	switch (bits_take(b, 2)) {
	case 0:
		(void)bits_take(b, b->n & 7);
		bits_fill(b);
		z->left = bits_take(b, 16);
		bits_fill(b);
		if ((z->left ^ bits_take(b, 16)) != 0xffff || bits_over(b))
			return false;
		bits_end(b);
		z->step = STORED;
		return true;
	case 1:
		for (int i = 0; i < 288; i++)
			length[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
		(void)table_make(&z->letters, length, 288);
		memset(length, 5, 32);
		(void)table_make(&z->places, length, 32);
		z->step = CODED;
		return true;
	case 2:
		break;
	default:
		return false;
	}
	letters = 257 + (int)bits_take(b, 5);
	places = 1 + (int)bits_take(b, 5);
	n = 4 + (int)bits_take(b, 4);
	if (letters > 286)
		return false;
	for (int i = 0; i < n; i++)
		length[order[i]] = (uint8_t)bits_get(b, 3);
	if (!table_make(&z->places, length, 19))
		return false;
	memset(length, 0, 19);
	for (int i = 0; i < letters + places;) {
		int s, times = 1, value = 0;

		bits_fill(b);
		if ((s = symbol(&z->places, b)) < 0)
			return false;
		if (s < 16)
			value = s;
		else if (s == 16) {
			if (!i)
				return false;
			value = length[i - 1];
			times = 3 + (int)bits_take(b, 2);
		} else
			times = s == 17 ? 3 + (int)bits_take(b, 3) :
			    11 + (int)bits_take(b, 7);
		if (i + times > letters + places)
			return false;
		while (times--)
			length[i++] = (uint8_t)value;
	}
	if (!length[256])
		return false;
	z->step = CODED;
	return table_make(&z->places, length + letters, places) &&
	    table_make(&z->letters, length, letters);
}

/* Fills out, up to its end or that of the block. */
static bool
coded(struct inflate *z)
{
	struct bits *b = &z->b;
	size_t at = z->at;

	while (at + 65538 + 2 < ROOM || (!z->big && at + 260 < ROOM)) {
		uint32_t size, far;
		int s;

		bits_fill(b);
		s = symbol(&z->letters, b);
		if (s >= 0 && s < 256) {
			z->out[at++] = (uint8_t)s;
			if (b->n >= LONGEST) {	/* Often there's another one. */
				if ((s = symbol(&z->letters, b)) >= 0 && s < 256) {
					z->out[at++] = (uint8_t)s;
					continue;
				}
			} else
				continue;
		}
		if (s < 0 || s > 285)
			return false;
		if (s == 256) {
			z->step = z->last ? END : HEAD;
			break;
		}
		bits_fill(b);
		if (s == 285 && z->big)
			size = 3 + bits_take(b, 16);
		else
			size = length_base[s - 257] +
			    bits_take(b, length_more[s - 257]);
		bits_fill(b);
		if ((s = symbol(&z->places, b)) < 0 || (s > 29 && !z->big))
			return false;
		bits_fill(b);
		if (s < 4)
			far = (uint32_t)s + 1;
		else {
			int more = s / 2 - 1;

			far = ((2u + (s & 1)) << more) + 1 + bits_take(b, more);
		}
		if (far > at)
			return false;
		if (far >= size)
			memcpy(z->out + at, z->out + at - far, size);
		else
			for (uint32_t i = 0; i < size; i++)
				z->out[at + i] = z->out[at + i - far];
		at += size;
		if (bits_over(b))
			return false;
	}
	z->at = at;
	return !bits_over(b);
}

static bool
gzip_head(struct inflate *z)
{
	struct in *in = z->b.in;
	int flags;

	/* After the first file there may be another, or zeros from a tape. */
	if (!in_look(in, 10) || in->p[0] != 0x1f || in->p[1] != 0x8b || in->p[2] != 8)
		return false;
	flags = in->p[3];
	in_pass(in, 10);
	if (flags & 4) {
		int n = in_byte(in);

		n |= in_byte(in) << 8;
		if (n < 0 || in_skip(in, (uint64_t)n) != (uint64_t)n)
			return false;
	}
	for (int bit = 8; bit <= 16; bit <<= 1)		/* A name, and a comment */
		if (flags & bit)
			for (int c; (c = in_byte(in)) != 0;)
				if (c < 0)
					return false;
	if (flags & 2)
		(void)in_skip(in, 2);
	z->crc = z->size = 0;
	z->last = false;
	z->step = HEAD;
	return true;
}

static bool
inflate_more(struct in *in)
{
	struct inflate *z = in->state;
	size_t from;

	if (z->at > WINDOW) {		/* Keep what may be repeated. */
		memmove(z->out, z->out + z->at - WINDOW, WINDOW);
		z->at = WINDOW;
	}
	from = z->at;
	while (z->at == from) {
		if (z->step == END) {
			struct in *of = z->b.in;

			bits_end(&z->b);
			if (!z->gzip)
				return false;
			if (z->any) {
				if (!in_look(of, 8))
					goto cut;
				if (le32(of->p) != z->crc ||
				    le32(of->p + 4) != z->size) {
					in->error = "the gzip data is damaged";
					return false;
				}
				in_pass(of, 8);
			}
			if (!gzip_head(z)) {
				if (!z->any)
					in->error = "the gzip data is damaged";
				return false;
			}
			z->any = true;
			from = z->at = 0;
		}
		if (z->step == HEAD && !head(z))
			goto bad;
		if (z->step == STORED) {
			size_t n = ROOM - z->at < z->left ? ROOM - z->at : z->left;

			if (in_read(z->b.in, z->out + z->at, n) != n)
				goto cut;
			z->at += n;
			if (!(z->left -= (uint32_t)n))
				z->step = z->last ? END : HEAD;
		}
		if (z->step == CODED && !coded(z))
			goto bad;
	}
	in->p = z->out + from;
	in->n = z->at - from;
	if (z->gzip) {
		z->crc = crc32_add(z->crc, in->p, in->n);
		z->size += (uint32_t)in->n;
	}
	return true;
bad:
	if (!bits_over(&z->b)) {
		in->error = "the packed data is damaged";
		return false;
	}
cut:
	in->error = z->b.in->error ? z->b.in->error : "the end is missing";
	return false;
}

struct in *
in_inflate(struct in *from, bool big)
{
	struct in *in = in_new(from, NULL, inflate_more, NULL, sizeof(struct inflate));
	struct inflate *z = in->state;

	z->b.in = from;
	z->big = big;
	return in;
}

struct in *
in_gzip(struct in *from)
{
	struct in *in = in_inflate(from, false);
	struct inflate *z = in->state;

	in->name = "gzip";
	z->gzip = true;
	z->step = END;
	return in;
}
