/* SPDX-License-Identifier: 0BSD */
/* Expanding .bz2: the steps of compress.c backwards */
#include <stdlib.h>
#include <string.h>

#include "own.h"

enum { QUICK = 10 };

struct table {
	uint16_t quick[1 << QUICK];	/* symbol << 5 | length, or 0 */
	uint32_t limit[LONGEST + 2];	/* The first code that's longer, in 20 bits */
	int32_t start[LONGEST + 1];
	uint16_t symbol[SYMBOLS];
};

struct expander {
	int step;			/* Where to go on: see NEED */
	uint64_t hold;
	int hold_n;

	int level, tables, pieces, kinds, symbols;
	int i, k, now, piece, left;	/* Of loops that can stop in the middle */
	uint32_t want_crc, crc, total_crc, origin, groups, bits;
	uint64_t magic;
	uint8_t recent[256], turn[TABLES], length[TABLES][SYMBOLS];
	uint8_t choice[1 << 15];
	struct table table[TABLES];
	int often[256];
	int n, run, run_digit;

	uint32_t *next;			/* next place << 8 | byte */
	uint32_t at;
	int todo, same, before, again;	/* Of what goes out */
};

static bool
table_make(struct table *t, const uint8_t *length, int n)
{
	int count[LONGEST + 1] = { 0 }, index[LONGEST + 2];
	uint32_t code = 0, next[LONGEST + 1];

	for (int i = 0; i < n; i++)
		count[length[i]]++;
	index[1] = 0;
	for (int len = 1; len <= LONGEST; len++) {
		next[len] = code;
		t->start[len] = index[len] - (int32_t)code;
		code += (uint32_t)count[len];
		if (code > 1u << len)
			return false;
		t->limit[len] = code << (LONGEST - len);
		code <<= 1;
		index[len + 1] = index[len] + count[len];
	}
	t->limit[LONGEST + 1] = UINT32_MAX;
	memset(t->quick, 0, sizeof(t->quick));
	for (int i = 0; i < n; i++) {
		int len = length[i];

		t->symbol[index[len]++] = (uint16_t)i;
		if (len <= QUICK) {
			uint32_t c = next[len]++ << (QUICK - len);

			for (uint32_t k = 0; k < 1u << (QUICK - len); k++)
				t->quick[c + k] = (uint16_t)(i << 5 | len);
		}
	}
	return true;
}

/* Waits until there are n bits, which can be in the next call. It never takes more bytes
 * than that, except within the symbols: after them come at least 80 bits. */
#define NEED(n)								\
	for (x->step = __LINE__;; ) {					\
		/* FALLTHROUGH */					\
		case __LINE__:						\
		if (x->hold_n >= (n))					\
			break;						\
		if (!s->avail_in)					\
			return BZ_OK;					\
		x->hold = x->hold << 8 | (uint8_t)*s->next_in;		\
		x->hold_n += 8;						\
		count_in(s, 1);						\
	}
#define TAKE(n)		(x->hold_n -= (n), (uint32_t)(x->hold >> x->hold_n &	\
    ((UINT64_C(1) << (n)) - 1)))

/* Reads until a block is there. Returns BZ_OK if it needs more, 1 with a block. */
static int
read_block(struct expander *x, bz_stream *s)
{
	int sym;

	switch (x->step) {
	case 0:
		NEED(32);
		x->bits = TAKE(32);
		if (x->bits < 0x425a6831 || x->bits > 0x425a6839)
			return BZ_DATA_ERROR_MAGIC;
		x->level = (int)x->bits - 0x425a6830;
		own_free(s, x->next);
		x->next = own_get(s, (size_t)x->level * 100000 * sizeof(*x->next));
		if (!x->next)
			return BZ_MEM_ERROR;
		x->total_crc = 0;
		/* FALLTHROUGH */
	case 1:
		NEED(48);
		x->magic = (uint64_t)TAKE(24) << 24;
		x->magic |= TAKE(24);
		if (x->magic == END_MAGIC) {
			NEED(32);
			x->want_crc = TAKE(32);
			return x->want_crc == x->total_crc ? BZ_STREAM_END :
			    BZ_DATA_ERROR;
		}
		if (x->magic != BLOCK_MAGIC)
			return BZ_DATA_ERROR;
		NEED(32);
		x->want_crc = TAKE(32);
		NEED(25);
		if (TAKE(1))	/* Shuffled: nothing did that since 1999. */
			return BZ_DATA_ERROR;
		x->origin = TAKE(24);

		NEED(16);
		x->groups = TAKE(16);
		x->kinds = 0;
		for (x->i = 0; x->i < 16; x->i++)
			if (x->groups >> (15 - x->i) & 1) {
				NEED(16);
				x->bits = TAKE(16);
				for (int k = 0; k < 16; k++)
					if (x->bits >> (15 - k) & 1)
						x->recent[x->kinds++] =
						    (uint8_t)(x->i * 16 + k);
			}
		if (!x->kinds)
			return BZ_DATA_ERROR;
		x->symbols = x->kinds + 2;

		NEED(18);
		x->tables = (int)TAKE(3);
		x->pieces = (int)TAKE(15);
		if (x->tables < 2 || x->tables > TABLES || !x->pieces)
			return BZ_DATA_ERROR;
		for (int t = 0; t < TABLES; t++)
			x->turn[t] = (uint8_t)t;
		for (x->i = 0; x->i < x->pieces; x->i++) {
			for (x->k = 0;; x->k++) {
				NEED(1);
				if (!TAKE(1))
					break;
				if (x->k + 1 >= x->tables)
					return BZ_DATA_ERROR;
			}
			{
				uint8_t t = x->turn[x->k];

				memmove(x->turn + 1, x->turn, (size_t)x->k);
				x->turn[0] = x->choice[x->i] = t;
			}
		}
		for (x->k = 0; x->k < x->tables; x->k++) {
			NEED(5);
			x->now = (int)TAKE(5);
			for (x->i = 0; x->i < x->symbols; x->i++) {
				for (;;) {
					if (x->now < 1 || x->now > LONGEST)
						return BZ_DATA_ERROR;
					NEED(1);
					if (!TAKE(1))
						break;
					NEED(1);
					x->now += TAKE(1) ? -1 : 1;
				}
				x->length[x->k][x->i] = (uint8_t)x->now;
			}
			if (!table_make(&x->table[x->k], x->length[x->k],
			    x->symbols))
				return BZ_DATA_ERROR;
		}

		memset(x->often, 0, sizeof(x->often));
		x->n = x->run = 0;
		x->run_digit = 1;
		x->piece = x->left = 0;
		for (;;) {
			NEED(LONGEST);
again:			if (!x->left) {
				if (x->piece == x->pieces)
					return BZ_DATA_ERROR;
				x->left = PIECE;
				x->piece++;
			}
			x->left--;
			{
				const struct table *t =
				    &x->table[x->choice[x->piece - 1]];
				uint32_t v = x->hold >> (x->hold_n - LONGEST) &
				    ((1u << LONGEST) - 1);
				unsigned q = t->quick[v >> (LONGEST - QUICK)];
				int len = QUICK + 1, most = x->level * 100000;

				if (q) {
					len = q & 31;
					sym = (int)(q >> 5);
				} else {
					while (v >= t->limit[len])
						len++;
					if (len > LONGEST)
						return BZ_DATA_ERROR;
					sym = t->symbol[t->start[len] +
					    (int32_t)(v >> (LONGEST - len))];
				}
				x->hold_n -= len;
				if (sym < 2) {
					if (x->run_digit > most)
						return BZ_DATA_ERROR;
					x->run += x->run_digit << sym;
					x->run_digit <<= 1;
				} else {
					uint8_t b = x->recent[0];

					if (x->run) {
						if (x->run > most - x->n)
							return BZ_DATA_ERROR;
						x->often[b] += x->run;
						for (; x->run; x->run--)
							x->next[x->n++] = b;
						x->run_digit = 1;
					}
					if (sym == x->symbols - 1)
						break;
					if (x->n == most)
						return BZ_DATA_ERROR;
					b = x->recent[sym - 1];
					memmove(x->recent + 1, x->recent,
					    (size_t)sym - 1);
					x->recent[0] = b;
					x->often[b]++;
					x->next[x->n++] = b;
				}
			}
			/* The quick way, as long as there is enough */
			if (x->hold_n >= LONGEST)
				goto again;
			if (s->avail_in >= 4) {
				const uint8_t *in = (const uint8_t *)s->next_in;

				x->hold = x->hold << 32 | (uint32_t)in[0] << 24 |
				    (uint32_t)in[1] << 16 | (uint32_t)in[2] << 8 |
				    in[3];
				x->hold_n += 32;
				count_in(s, 4);
				goto again;
			}
		}
	}

	/* Which byte comes after which */
	if (x->origin >= (uint32_t)x->n)
		return BZ_DATA_ERROR;
	{
		uint32_t sum = 0, start[256];

		for (int i = 0; i < 256; i++) {
			start[i] = sum;
			sum += (uint32_t)x->often[i];
		}
		for (int i = 0; i < x->n; i++)
			x->next[start[x->next[i] & 255]++] |= (uint32_t)i << 8;
	}
	x->at = x->next[x->origin] >> 8;
	x->todo = x->n;
	x->same = x->again = 0;
	x->before = -1;
	x->crc = ~0u;
	return 1;
}

/* Gives out what there is of the block. True when that was all. */
static bool
give(struct expander *x, bz_stream *s)
{
	uint8_t *out = (uint8_t *)s->next_out, *end = out + s->avail_out;
	uint32_t at = x->at, crc = x->crc;
	int todo = x->todo, same = x->same, before = x->before, again = x->again;

	for (;;) {
		for (; again && out < end; again--) {
			*out++ = (uint8_t)before;
			crc = crc_byte(crc, (uint8_t)before);
		}
		if (out == end || !todo)
			break;
		{
			uint32_t v = x->next[at];
			uint8_t b = (uint8_t)v;

			at = v >> 8;
			todo--;
			if (same == 4) {
				again = b;
				same = 0;
				continue;
			}
			same = b == before ? same + 1 : 1;
			before = b;
			*out++ = b;
			crc = crc_byte(crc, b);
		}
	}
	count_out(s, (unsigned)(out - (uint8_t *)s->next_out));
	x->at = at;
	x->crc = crc;
	x->todo = todo;
	x->same = same;
	x->before = before;
	x->again = again;
	return !todo && !again;
}

int
BZ2_bzDecompressInit(bz_stream *s, int verbosity, int little)
{
	struct expander *x;

	if (!s || verbosity < 0 || verbosity > 4 || (little != 0 && little != 1))
		return BZ_PARAM_ERROR;
	if (!(x = own_get(s, sizeof(*x))))
		return BZ_MEM_ERROR;
	crc_make();
	memset(x, 0, sizeof(*x));
	s->state = x;
	s->total_in_lo32 = s->total_in_hi32 = 0;
	s->total_out_lo32 = s->total_out_hi32 = 0;
	return BZ_OK;
}

int
BZ2_bzDecompress(bz_stream *s)
{
	struct expander *x = s ? s->state : NULL;

	if (!x)
		return BZ_PARAM_ERROR;
	if (x->step < 0)
		return BZ_SEQUENCE_ERROR;
	for (;;) {
		int e;

		if (x->todo || x->again) {
			if (!give(x, s))
				return BZ_OK;
			if (~x->crc != x->want_crc) {
				x->step = -1;
				x->todo = x->again = 0;
				return BZ_DATA_ERROR;
			}
			x->total_crc = (x->total_crc << 1 | x->total_crc >> 31) ^
			    x->want_crc;
			x->step = 1;
		}
		e = read_block(x, s);
		if (e == 1)
			continue;
		if (e != BZ_OK)
			x->step = -1;
		return e;
	}
}

int
BZ2_bzDecompressEnd(bz_stream *s)
{
	struct expander *x = s ? s->state : NULL;

	if (!x)
		return BZ_PARAM_ERROR;
	own_free(s, x->next);
	own_free(s, x);
	s->state = NULL;
	return BZ_OK;
}

int
BZ2_bzBuffToBuffDecompress(char *to, unsigned *to_n, char *from, unsigned from_n,
    int little, int verbosity)
{
	bz_stream s;
	int e;

	if (!to || !to_n || !from)
		return BZ_PARAM_ERROR;
	memset(&s, 0, sizeof(s));
	if ((e = BZ2_bzDecompressInit(&s, verbosity, little)) != BZ_OK)
		return e;
	s.next_in = from;
	s.avail_in = from_n;
	s.next_out = to;
	s.avail_out = *to_n;
	e = BZ2_bzDecompress(&s);
	(void)BZ2_bzDecompressEnd(&s);
	if (e == BZ_OK)
		return s.avail_out ? BZ_UNEXPECTED_EOF : BZ_OUTBUFF_FULL;
	if (e != BZ_STREAM_END)
		return e;
	*to_n -= s.avail_out;
	return BZ_OK;
}
