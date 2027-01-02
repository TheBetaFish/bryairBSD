/* SPDX-License-Identifier: 0BSD */
/* Unpacking what zstd(1) makes: RFC 8878 */
#include <stdlib.h>

#include "flow.h"

enum {
	MAGIC = 0xfd2fb528, OTHER = 0x184d2a50, BLOCK = 1 << 17, PAD = 16,
	HUFF_BITS = 11, FSE_BITS = 9, MOST_WINDOW = 31
};

struct state {
	uint16_t next;
	uint8_t symbol, bits;
};

struct fse {
	int bits;
	struct state state[1 << FSE_BITS];
};

struct huff {
	int bits;			/* 0 if there's none yet */
	struct { uint8_t symbol, bits; } code[1 << HUFF_BITS];
};

enum { LITS, OFFS, SIZES, KINDS };

struct zstd {
	bool open, any, sum, last, has_size;
	uint64_t size, window, seen;
	struct xxh hash;
	struct huff huff;
	struct fse fse[KINDS];
	bool have[KINDS];
	uint64_t repeat[3];

	uint8_t *out;
	size_t at, room;
	const uint8_t *lit;
	size_t lits;
	uint8_t in[BLOCK + PAD], plain[BLOCK + PAD];
};

/* ---- Bits that are read from the end on ---- */

struct back {
	const uint8_t *p;
	int64_t at;			/* bits before this are still to come */
};

static bool
back_start(struct back *b, const uint8_t *p, size_t n)
{
	if (!n || !p[n - 1])
		return false;
	b->p = p;
	b->at = (int64_t)n * 8 - 8 + (31 - __builtin_clz(p[n - 1]));
	return true;
}

/* Before the start there are zeros. There are PAD bytes after the end. */
static inline uint64_t
back_look(const struct back *b, int n)
{
	int64_t at = b->at - n;
	uint64_t mask = (UINT64_C(1) << n) - 1;

	if (at >= 0)
		return le64(b->p + (at >> 3)) >> (at & 7) & mask;
	if (b->at <= 0)
		return 0;
	return (le64(b->p) & ((UINT64_C(1) << b->at) - 1)) << -at;
}

static inline uint64_t
back_get(struct back *b, int n)
{
	uint64_t v = back_look(b, n);

	b->at -= n;
	return v;
}

/* ---- Tables ---- */

static bool
fse_make(struct fse *t, const int16_t *often, int n, int bits)
{
	int size = 1 << bits, end = size, at = 0, step = (size >> 1) + (size >> 3) + 3;
	uint16_t next[256];

	t->bits = bits;
	for (int s = 0; s < n; s++) {
		next[s] = (uint16_t)(often[s] < 0 ? 1 : often[s]);
		if (often[s] < 0)
			t->state[--end].symbol = (uint8_t)s;
	}
	for (int s = 0; s < n; s++)
		for (int i = 0; i < often[s]; i++) {
			t->state[at].symbol = (uint8_t)s;
			do
				at = (at + step) & (size - 1);
			while (at >= end);
		}
	if (at)
		return false;
	for (int i = 0; i < size; i++) {
		int v = next[t->state[i].symbol]++;
		int k = bits - (31 - __builtin_clz((unsigned)v));

		t->state[i].bits = (uint8_t)k;
		t->state[i].next = (uint16_t)((v << k) - size);
	}
	return true;
}

/* Returns how many bytes it took, or 0. */
static size_t
fse_read(struct fse *t, const uint8_t *p, size_t n, int symbols, int most)
{
	int16_t often[256];
	size_t at = 4;
	int bits = (p[0] & 15) + 5, left, s = 0;

	if (!n || bits > most)
		return 0;
	left = 1 << bits;
	while (left > 0) {
		/* A number up to left + 1. The small ones take one bit less. */
		int top = left + 1, k = 32 - __builtin_clz((unsigned)top), v, spare;

		if (s >= symbols || at > n * 8)
			return 0;
		v = (int)(le32(p + at / 8) >> (at & 7));
		spare = (1 << k) - 1 - top;
		if ((v & ((1 << (k - 1)) - 1)) < spare) {
			v &= (1 << (k - 1)) - 1;
			at += (size_t)k - 1;
		} else {
			v &= (1 << k) - 1;
			if (v >= 1 << (k - 1))
				v -= spare;
			at += (size_t)k;
		}
		often[s++] = (int16_t)--v;
		left -= v < 0 ? 1 : v;
		if (!v)
			for (int more = 3; more == 3;) {
				if (at > n * 8)
					return 0;
				more = (int)(le32(p + at / 8) >> (at & 7)) & 3;
				at += 2;
				if (s + more > symbols)
					return 0;
				for (int i = 0; i < more; i++)
					often[s++] = 0;
			}
	}
	at = (at + 7) / 8;
	return left || at > n || !fse_make(t, often, s, bits) ? 0 : at;
}

static size_t
huff_read(struct huff *h, const uint8_t *p, size_t n)
{
	uint8_t weight[256] = { 0 };
	int count[HUFF_BITS + 2] = { 0 }, symbols = 0, bits, left, at;
	size_t used;
	uint32_t sum = 0;

	if (!n)
		return 0;
	if (p[0] >= 128) {
		symbols = p[0] - 127;
		used = 1 + (size_t)(symbols + 1) / 2;
		if (used > n)
			return 0;
		for (int i = 0; i < symbols; i++)
			weight[i] = i & 1 ? p[1 + i / 2] & 15 : p[1 + i / 2] >> 4;
	} else {
		struct fse t;
		struct back b;
		size_t head;
		unsigned one, two;

		used = 1 + (size_t)p[0];
		if (used > n || !(head = fse_read(&t, p + 1, used - 1, 256, 6)) ||
		    !back_start(&b, p + 1 + head, used - 1 - head))
			return 0;
		one = (unsigned)back_get(&b, t.bits);
		two = (unsigned)back_get(&b, t.bits);
		if (b.at < 0)
			return 0;
		for (;;) {
			unsigned *s = symbols & 1 ? &two : &one;

			if (symbols > 253)
				return 0;
			weight[symbols++] = t.state[*s].symbol;
			if (b.at < t.state[*s].bits) {
				s = s == &one ? &two : &one;
				weight[symbols++] = t.state[*s].symbol;
				break;
			}
			*s = t.state[*s].next +
			    (unsigned)back_get(&b, t.state[*s].bits);
		}
	}
	for (int i = 0; i < symbols; i++) {
		if (weight[i] > HUFF_BITS)
			return 0;
		sum += weight[i] ? 1u << (weight[i] - 1) : 0;
	}
	if (!sum)
		return 0;
	/* The last one isn't said: it's what is missing. */
	bits = 32 - __builtin_clz(sum);
	left = (1 << bits) - (int)sum;
	if (bits > (int)HUFF_BITS || (left & (left - 1)))
		return 0;
	weight[symbols++] = (uint8_t)(32 - __builtin_clz((unsigned)left));
	for (int i = 0; i < symbols; i++)
		count[weight[i]]++;
	if (count[1] < 2 || count[1] & 1)
		return 0;
	h->bits = bits;
	at = 0;
	for (int w = 1; w <= bits; w++)
		for (int i = 0; i < symbols; i++)
			if (weight[i] == w)
				for (int k = 0; k < 1 << (w - 1); k++, at++) {
					h->code[at].symbol = (uint8_t)i;
					h->code[at].bits = (uint8_t)(bits + 1 - w);
				}
	return used;
}

static bool
huff_open(const struct huff *h, const uint8_t *p, size_t n, uint8_t *to, size_t size)
{
	uint8_t *end = to + size;
	struct back b;

	if (!back_start(&b, p, n))
		return false;
	while (end - to >= 4 && b.at >= 56) {	/* 44 bits at most */
		uint64_t v = le64(b.p + ((b.at - 56) >> 3)) << (8 - (b.at & 7));
		int all = 0;

		for (int i = 0; i < 4; i++) {
			unsigned k = (unsigned)(v << all >> (64 - h->bits));

			*to++ = h->code[k].symbol;
			all += h->code[k].bits;
		}
		b.at -= all;
	}
	while (to < end) {
		unsigned k = (unsigned)back_look(&b, h->bits);

		*to++ = h->code[k].symbol;
		b.at -= h->code[k].bits;
	}
	return b.at == 0;
}

/* ---- Blocks ---- */

/* Returns how many bytes the literals took, or 0. */
static size_t
literals(struct zstd *z, const uint8_t *p, size_t n)
{
	int kind = p[0] & 3, form = p[0] >> 2 & 3;
	size_t head, size, packed, part;
	const uint8_t *q;

	if (kind < 2) {
		head = form == 1 ? 2 : form == 3 ? 3 : 1;
		if (head > n)
			return 0;
		size = form == 1 ? le16(p) >> 4 : form == 3 ?
		    (le16(p) | (uint32_t)p[2] << 16) >> 4 : p[0] >> 3;
		if (size > BLOCK)
			return 0;
		z->lits = size;
		if (kind == 0) {
			if (size > n - head)
				return 0;
			z->lit = p + head;
			return head + size;
		}
		if (head == n)
			return 0;
		memset(z->plain, p[head], size);
		z->lit = z->plain;
		return head + 1;
	}
	head = form < 2 ? 3 : form == 2 ? 4 : 5;
	if (head > n)
		return 0;
	{
		uint64_t v = le64(p) >> 4;
		int k = form < 2 ? 10 : form == 2 ? 14 : 18;

		size = v & ((1u << k) - 1);
		packed = v >> k & ((1u << k) - 1);
	}
	if (size > BLOCK || packed > n - head || !packed)
		return 0;
	q = p + head;
	n = packed;
	if (kind == 2) {
		size_t k = huff_read(&z->huff, q, n);

		if (!k)
			return 0;
		q += k;
		n -= k;
	} else if (!z->huff.bits)
		return 0;
	z->lit = z->plain;
	z->lits = size;
	if (!form)
		return huff_open(&z->huff, q, n, z->plain, size) ? head + packed : 0;
	/* Four parts, with the sizes of three before them */
	part = (size + 3) / 4;
	if (n < 6 || part * 3 > size)
		return 0;
	{
		size_t one = le16(q), two = le16(q + 2), three = le16(q + 4);

		n -= 6;
		q += 6;
		if (one + two + three > n ||
		    !huff_open(&z->huff, q, one, z->plain, part) ||
		    !huff_open(&z->huff, q + one, two, z->plain + part, part) ||
		    !huff_open(&z->huff, q + one + two, three, z->plain + part * 2,
		    part) || !huff_open(&z->huff, q + one + two + three,
		    n - one - two - three, z->plain + part * 3, size - part * 3))
			return 0;
	}
	return head + packed;
}

static const uint32_t lit_base[36] = {
	0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 18, 20, 22, 24, 28,
	32, 40, 48, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768, 65536
};
static const uint8_t lit_bits[36] = {
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 4, 6,
	7, 8, 9, 10, 11, 12, 13, 14, 15, 16
};
static const uint32_t size_base[53] = {
	3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23,
	24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 37, 39, 41, 43, 47, 51, 59,
	67, 83, 99, 131, 259, 515, 1027, 2051, 4099, 8195, 16387, 32771, 65539
};
static const uint8_t size_bits[53] = {
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 4, 4, 5, 7, 8, 9, 10, 11, 12, 13,
	14, 15, 16
};

static const struct {
	int bits, n, most;
	int16_t often[53];
} usual[KINDS] = {
	{ 6, 36, 9, { 4, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 2, 2, 2, 2, 2,
	    2, 2, 2, 2, 3, 2, 1, 1, 1, 1, 1, -1, -1, -1, -1 } },
	{ 5, 29, 8, { 1, 1, 1, 1, 1, 1, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	    1, 1, 1, -1, -1, -1, -1, -1 } },
	{ 6, 53, 9, { 1, 4, 3, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	    -1, -1, -1, -1, -1, -1, -1 } }
};
static const int symbols[KINDS] = { 36, 32, 53 };

static bool
tables(struct zstd *z, int modes, const uint8_t **p, const uint8_t *end)
{
	for (int kind = 0; kind < KINDS; kind++) {
		struct fse *t = &z->fse[kind];
		size_t k;

		switch (modes >> (6 - 2 * kind) & 3) {
		case 0:
			(void)fse_make(t, usual[kind].often, usual[kind].n,
			    usual[kind].bits);
			break;
		case 1:
			if (*p == end || **p >= symbols[kind])
				return false;
			t->bits = 0;
			t->state[0] = (struct state){ 0, *(*p)++, 0 };
			break;
		case 2:
			k = fse_read(t, *p, (size_t)(end - *p), symbols[kind],
			    usual[kind].most);
			if (!k)
				return false;
			*p += k;
			break;
		default:
			if (!z->have[kind])
				return false;
		}
		z->have[kind] = true;
	}
	return true;
}

static inline void
bring(uint8_t *to, size_t far, size_t size)
{
	const uint8_t *from = to - far;

	if (far >= 16) {		/* There's room for more after the end. */
		for (size_t i = 0; i < size; i += 16)
			memcpy(to + i, from + i, 16);
	} else
		for (size_t i = 0; i < size; i++)
			to[i] = from[i];
}

static bool
block_open(struct zstd *z, size_t n)
{
	const uint8_t *p = z->in, *end = p + n;
	uint8_t *to = z->out + z->at, *stop = to + BLOCK;
	unsigned lit_state, off_state, size_state;
	size_t k, count;
	struct back b;

	if (n < 2 || !(k = literals(z, p, n)) || k == n)
		return false;
	p += k;
	count = *p++;
	if (count >= 128) {
		if (count == 255) {
			if (end - p < 2)
				return false;
			count = le16(p) + 0x7f00;
			p += 2;
		} else {
			if (p == end)
				return false;
			count = (count - 128) << 8 | *p++;
		}
	}
	if (count) {
		int modes;

		if (p == end)
			return false;
		modes = *p++;
		if (modes & 3 || !tables(z, modes, &p, end) ||
		    !back_start(&b, p, (size_t)(end - p)))
			return false;
		lit_state = (unsigned)back_get(&b, z->fse[LITS].bits);
		off_state = (unsigned)back_get(&b, z->fse[OFFS].bits);
		size_state = (unsigned)back_get(&b, z->fse[SIZES].bits);
	} else if (p != end)
		return false;

	while (count--) {
		const struct state *ls = &z->fse[LITS].state[lit_state];
		const struct state *os = &z->fse[OFFS].state[off_state];
		const struct state *ms = &z->fse[SIZES].state[size_state];
		uint64_t far = (UINT64_C(1) << os->symbol) + back_get(&b, os->symbol);
		size_t size = size_base[ms->symbol] +
		    (size_t)back_get(&b, size_bits[ms->symbol]);
		size_t plain = lit_base[ls->symbol] +
		    (size_t)back_get(&b, lit_bits[ls->symbol]);

		if (far > 3) {
			far -= 3;
			z->repeat[2] = z->repeat[1];
			z->repeat[1] = z->repeat[0];
			z->repeat[0] = far;
		} else {		/* One of the last three again */
			int i = (int)far - 1 + !plain;

			far = i == 3 ? z->repeat[0] - 1 : z->repeat[i];
			if (i) {
				if (i > 1)
					z->repeat[2] = z->repeat[1];
				z->repeat[1] = z->repeat[0];
				z->repeat[0] = far;
			}
		}
		if (count) {
			lit_state = ls->next + (unsigned)back_get(&b, ls->bits);
			size_state = ms->next + (unsigned)back_get(&b, ms->bits);
			off_state = os->next + (unsigned)back_get(&b, os->bits);
		}
		if (b.at < 0 || plain > z->lits || plain + size > (size_t)(stop - to))
			return false;
		memcpy(to, z->lit, plain);
		to += plain;
		z->lit += plain;
		z->lits -= plain;
		if (!far || far > (size_t)(to - z->out) || far > z->seen +
		    (size_t)(to - z->out) - z->at || far > z->window)
			return false;
		bring(to, (size_t)far, size);
		to += size;
		if (!count && b.at)
			return false;
	}
	if (z->lits > (size_t)(stop - to))
		return false;
	memcpy(to, z->lit, z->lits);
	to += z->lits;
	z->at = (size_t)(to - z->out);
	return true;
}

/* ---- Frames ---- */

/* Returns 1 when there's another one, 0 at the end, and -1 if it's damaged. */
static int
frame_open(struct zstd *z, struct in *from)
{
	static const uint8_t ids[4] = { 0, 1, 2, 4 };
	uint8_t head[16];
	uint32_t magic;
	size_t sizes, n, at = 1;

	for (;;) {
		if (!in_look(from, 4))
			return from->n && !z->any ? -1 : 0;
		magic = le32(from->p);
		if ((magic & ~15u) != OTHER)
			break;
		in_pass(from, 4);
		if (!in_look(from, 4))
			return -1;
		n = le32(from->p);
		in_pass(from, 4);
		if (in_skip(from, n) != n)
			return -1;
		z->any = true;
	}
	if (magic != MAGIC)
		return z->any ? 0 : -1;
	in_pass(from, 4);
	z->any = z->open = true;
	memset(head, 0, sizeof(head));
	if (in_read(from, head, 1) != 1 || head[0] & 8)
		return -1;
	sizes = head[0] >> 6 ? (size_t)1 << (head[0] >> 6) : head[0] >> 5 & 1;
	n = !(head[0] >> 5 & 1) + ids[head[0] & 3] + sizes;
	if (in_read(from, head + 1, n) != n)
		return -1;
	if (!(head[0] >> 5 & 1)) {
		int bits = 10 + (head[1] >> 3);

		if (bits > (int)MOST_WINDOW)
			return -1;
		z->window = (UINT64_C(1) << bits) + ((UINT64_C(1) << bits) >> 3) *
		    (head[1] & 7);
		at++;
	}
	for (int i = 0; i < ids[head[0] & 3]; i++)
		if (head[at++])
			return -1;	/* It needs a dictionary. */
	z->has_size = sizes;
	z->size = le64(head + at) & (sizes > 7 ? UINT64_MAX :
	    (UINT64_C(1) << (sizes * 8)) - 1);
	if (sizes == 2)
		z->size += 256;
	if (head[0] >> 5 & 1)
		z->window = z->size;
	if (z->window > UINT64_C(1) << MOST_WINDOW)
		return -1;
	if (z->window < 1024)
		z->window = 1024;
	n = (size_t)z->window + (z->window < 1 << 23 ? (size_t)z->window : 1 << 23) +
	    BLOCK + PAD * 2;
	if (n > z->room) {
		free(z->out);
		if (!(z->out = malloc(z->room = n)))
			die("there isn't enough memory");
	}
	z->at = 0;
	z->seen = 0;
	z->sum = head[0] >> 2 & 1;
	z->huff.bits = 0;
	memset(z->have, 0, sizeof(z->have));
	z->repeat[0] = 1;
	z->repeat[1] = 4;
	z->repeat[2] = 8;
	z->last = false;
	xxh_start(&z->hash, 8);
	return 1;
}

static bool
zstd_more(struct in *in)
{
	struct zstd *z = in->state;
	struct in *from = in->from;
	size_t n, start;
	uint32_t head;

	for (;;) {
		if (!z->open) {
			int e = frame_open(z, from);

			if (e < 0)
				goto bad;
			if (!e)
				return false;
		}
		if (z->last) {
			z->open = false;
			if (z->has_size && z->seen != z->size)
				goto bad;
			if (!z->sum)
				continue;
			if (!in_look(from, 4) || le32(from->p) != xxh_end(&z->hash))
				goto bad;
			in_pass(from, 4);
			continue;
		}
		if (!in_look(from, 3))
			goto bad;
		head = le16(from->p) | (uint32_t)from->p[2] << 16;
		in_pass(from, 3);
		z->last = head & 1;
		n = head >> 3;
		if (z->at + BLOCK + PAD > z->room) {
			size_t keep = z->at < z->window ? z->at : (size_t)z->window;

			memmove(z->out, z->out + z->at - keep, keep);
			z->at = keep;
		}
		start = z->at;
		if (n > BLOCK)
			goto bad;
		switch (head >> 1 & 3) {
		case 0:
			if (in_read(from, z->out + z->at, n) != n)
				goto bad;
			z->at += n;
			break;
		case 1: {
			int b = in_byte(from);

			if (b < 0)
				goto bad;
			memset(z->out + z->at, b, n);
			z->at += n;
			break;
		}
		case 2:
			if (in_read(from, z->in, n) != n)
				goto bad;
			memset(z->in + n, 0, PAD);
			if (!block_open(z, n))
				goto bad;
			break;
		default:
			goto bad;
		}
		in->p = z->out + start;
		in->n = z->at - start;
		z->seen += in->n;
		if (z->sum)
			xxh_add(&z->hash, in->p, in->n);
		return true;
	}
bad:
	in->error = from->error ? from->error : "the zstd data is damaged";
	return false;
}

static void
zstd_close(struct in *in)
{
	free(((struct zstd *)in->state)->out);
}

struct in *
in_zstd(struct in *from)
{
	return in_new(from, "zstd", zstd_more, zstd_close, sizeof(struct zstd));
}
