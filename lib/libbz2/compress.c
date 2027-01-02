/* SPDX-License-Identifier: 0BSD */
/*
 * Making .bz2. Each block goes through these steps: four or more equal bytes become four
 * and a count; all turns of the block are put in order, which brings bytes together that
 * come before the same things; each byte becomes how long ago it was last seen, which
 * gives a lot of zeros; and that is written with codes that are short for what's common.
 */
#include <stdlib.h>
#include <string.h>

#include "own.h"

enum { CODE_MOST = 17, ROUNDS = 4 };

struct packer {
	int level, action;
	bool started, ending, done;

	uint8_t *block;			/* After the first step */
	int n, room;
	int run_byte, run;		/* What isn't in it yet */
	uint32_t crc, total_crc;

	uint8_t *last;
	int32_t *sort_room;
	uint16_t *symbol;		/* In sort_room, after what stays in use */

	uint8_t *out;
	size_t out_n, out_at, out_room;
	uint64_t hold;
	int hold_n;
};

/* ---- Bits ---- */

static void
put(struct packer *p, int n, uint32_t v)
{
	p->hold = p->hold << n | v;
	p->hold_n += n;
	while (p->hold_n >= 8) {
		p->hold_n -= 8;
		p->out[p->out_n++] = (uint8_t)(p->hold >> p->hold_n);
	}
}

static void
put48(struct packer *p, uint64_t v)
{
	put(p, 24, (uint32_t)(v >> 24));
	put(p, 24, (uint32_t)v & 0xffffff);
}

/* ---- Codes ---- */

/* The best length for each symbol, if none may be longer than CODE_MOST */
static void
code_lengths(const int *often, int n, uint8_t *length)
{
	int weight[SYMBOLS], order[SYMBOLS], up[SYMBOLS * 2];
	long sum[SYMBOLS * 2];
	uint8_t deep[SYMBOLS * 2];

	for (int i = 0; i < n; i++)
		weight[i] = often[i] ? often[i] : 1;
	for (;;) {
		int leaf = 0, tree = n, nodes = n, most = 0;

		/* Sort them: they're few, and nearly in order the next time. */
		for (int i = 0; i < n; i++) {
			int k = i;

			for (; k > 0 && weight[order[k - 1]] > weight[i]; k--)
				order[k] = order[k - 1];
			order[k] = i;
		}
		for (int i = 0; i < n; i++)
			sum[i] = weight[order[i]];
		/* Take the two smallest together until one is left. Those made are
		 * in order by themselves. */
		for (; nodes < 2 * n - 1; nodes++) {
			sum[nodes] = 0;
			for (int k = 0; k < 2; k++) {
				int small = leaf < n && (tree >= nodes ||
				    sum[leaf] <= sum[tree]) ? leaf++ : tree++;

				sum[nodes] += sum[small];
				up[small] = nodes;
			}
		}
		deep[nodes - 1] = 0;
		for (int i = nodes - 2; i >= 0; i--) {
			deep[i] = (uint8_t)(deep[up[i]] + 1);
			if (i < n) {
				length[order[i]] = deep[i];
				if (deep[i] > most)
					most = deep[i];
			}
		}
		if (most <= CODE_MOST)
			return;
		for (int i = 0; i < n; i++)
			weight[i] = weight[i] / 2 + 1;
	}
}

static void
codes(const uint8_t *length, int n, uint32_t *code)
{
	uint32_t next = 0;

	for (int len = 1; len <= CODE_MOST; len++, next <<= 1)
		for (int i = 0; i < n; i++)
			if (length[i] == len)
				code[i] = next++;
}

/* ---- A block ---- */

static void
write_symbols(struct packer *p, const int *often, int n, int symbols)
{
	static const int limits[] = { 200, 600, 1200, 2400 };
	uint8_t length[TABLES][SYMBOLS], recent[TABLES];
	uint32_t code[TABLES][SYMBOLS];
	int count[TABLES][SYMBOLS], tables = 2, pieces = (n + PIECE - 1) / PIECE;
	uint8_t *choice = p->block;	/* Nobody needs that any more. */
	int from = 0, left = n;

	while (tables < TABLES && n >= limits[tables - 2])
		tables++;

	/* To start with, each table likes a part of the symbols. */
	for (int t = 0; t < tables; t++) {
		int to = from, sum = 0;

		while (to < symbols && (sum == 0 || sum < left / (tables - t)))
			sum += often[to++];
		if (t == tables - 1)
			to = symbols;
		for (int i = 0; i < symbols; i++)
			length[t][i] = i >= from && i < to ? 0 : 15;
		from = to;
		left -= sum;
	}
	for (int round = 0; round < ROUNDS; round++) {
		memset(count, 0, sizeof(count));
		for (int k = 0; k < pieces; k++) {
			const uint16_t *s = p->symbol + k * PIECE;
			int size = k < pieces - 1 ? PIECE : n - k * PIECE;
			int best = 0, cost[TABLES] = { 0 };

			for (int i = 0; i < size; i++)
				for (int t = 0; t < tables; t++)
					cost[t] += length[t][s[i]];
			for (int t = 1; t < tables; t++)
				if (cost[t] < cost[best])
					best = t;
			choice[k] = (uint8_t)best;
			for (int i = 0; i < size; i++)
				count[best][s[i]]++;
		}
		for (int t = 0; t < tables; t++)
			code_lengths(count[t], symbols, length[t]);
	}

	put(p, 3, (uint32_t)tables);
	put(p, 15, (uint32_t)pieces);
	for (int t = 0; t < tables; t++)
		recent[t] = (uint8_t)t;
	for (int k = 0; k < pieces; k++) {
		int at = 0;

		while (recent[at] != choice[k])
			at++;
		put(p, at + 1, (1u << (at + 1)) - 2);
		memmove(recent + 1, recent, (size_t)at);
		recent[0] = choice[k];
	}
	for (int t = 0; t < tables; t++) {
		int now = length[t][0];

		codes(length[t], symbols, code[t]);
		put(p, 5, (uint32_t)now);
		for (int i = 0; i < symbols; i++) {
			for (; now < length[t][i]; now++)
				put(p, 2, 2);
			for (; now > length[t][i]; now--)
				put(p, 2, 3);
			put(p, 1, 0);
		}
	}
	for (int i = 0; i < n; i++) {
		int t = choice[i / PIECE], s = p->symbol[i];

		put(p, length[t][s], code[t][s]);
	}
}

static bool
write_block(struct packer *p)
{
	uint8_t recent[256];
	bool used[256] = { false };
	int often[SYMBOLS] = { 0 }, origin, kinds = 0, n = 0, zeros = 0;

	for (int i = 0; i < p->n; i++)
		used[p->block[i]] = true;
	origin = sort_turns(p->block, p->n, p->last, p->sort_room);
	if (origin < 0)
		return false;
	p->total_crc = (p->total_crc << 1 | p->total_crc >> 31) ^ ~p->crc;

	put48(p, BLOCK_MAGIC);
	put(p, 16, ~p->crc >> 16);
	put(p, 16, ~p->crc & 0xffff);
	put(p, 1, 0);			/* Not shuffled, as it was once done */
	put(p, 24, (uint32_t)origin);
	for (int i = 0; i < 16; i++) {
		bool any = false;

		for (int k = 0; k < 16; k++)
			any |= used[i * 16 + k];
		put(p, 1, any);
	}
	for (int i = 0; i < 16; i++) {
		uint32_t bits = 0;

		for (int k = 0; k < 16; k++) {
			bits = bits << 1 | used[i * 16 + k];
			if (used[i * 16 + k])
				recent[kinds++] = (uint8_t)(i * 16 + k);
		}
		if (bits)
			put(p, 16, bits);
	}

	/* How long ago each was seen. Zeros are counted in digits that mean 1 and 2. */
	for (int i = 0; i <= p->n; i++) {
		uint8_t b = i < p->n ? p->last[i] : 0;
		int at = 0;

		if (i < p->n && recent[0] == b) {
			zeros++;
			continue;
		}
		for (; zeros > 0; zeros = (zeros - 1) / 2) {
			int digit = (zeros - 1) & 1;

			p->symbol[n++] = (uint16_t)digit;
			often[digit]++;
		}
		if (i == p->n)
			break;
		{
			uint8_t carry = recent[0], next;

			do {
				next = recent[++at];
				recent[at] = carry;
				carry = next;
			} while (next != b);
			recent[0] = b;
		}
		p->symbol[n++] = (uint16_t)(at + 1);
		often[at + 1]++;
	}
	p->symbol[n++] = (uint16_t)(kinds + 1);
	often[kinds + 1]++;
	write_symbols(p, often, n, kinds + 2);
	p->n = 0;
	p->crc = ~0u;
	return true;
}

/* ---- What comes in ---- */

static void
add_run(struct packer *p)
{
	int n = p->run < 4 ? p->run : 4;

	for (int i = 0; i < n; i++)
		p->block[p->n++] = (uint8_t)p->run_byte;
	if (p->run >= 4)
		p->block[p->n++] = (uint8_t)(p->run - 4);
	p->run = 0;
	p->run_byte = -1;
}

/* Takes as much as the block has room for. */
static void
take(struct packer *p, bz_stream *s)
{
	const uint8_t *in = (const uint8_t *)s->next_in, *end = in + s->avail_in;
	uint32_t crc = p->crc;

	while (in < end && p->n + 5 < p->room) {
		uint8_t b = *in++;

		crc = crc_byte(crc, b);
		if (b == p->run_byte) {
			if (++p->run == 255)
				add_run(p);
			continue;
		}
		if (p->run == 1)
			p->block[p->n++] = (uint8_t)p->run_byte;
		else if (p->run)
			add_run(p);
		p->run_byte = b;
		p->run = 1;
	}
	p->crc = crc;
	count_in(s, (unsigned)(in - (const uint8_t *)s->next_in));
}

int
BZ2_bzCompressInit(bz_stream *s, int level, int verbosity, int work)
{
	struct packer *p;
	size_t n;

	(void)verbosity;
	if (!s || level < 1 || level > 9 || work < 0 || work > 250)
		return BZ_PARAM_ERROR;
	if (!(p = own_get(s, sizeof(*p))))
		return BZ_MEM_ERROR;
	crc_make();
	memset(p, 0, sizeof(*p));
	p->level = level;
	p->room = level * 100000 - 19;	/* As others do, who count on it */
	n = (size_t)p->room;
	p->out_room = n * 2 + 65536;
	p->block = own_get(s, n + 8);
	p->last = own_get(s, n + 8);
	p->sort_room = own_get(s, (n + n / 2 + 1024) * sizeof(int32_t));
	p->out = own_get(s, p->out_room);
	s->state = p;
	if (!p->block || !p->last || !p->sort_room || !p->out) {
		BZ2_bzCompressEnd(s);
		return BZ_MEM_ERROR;
	}
	p->symbol = (uint16_t *)(p->sort_room + n + 512);
	p->run_byte = -1;
	p->crc = ~0u;
	s->total_in_lo32 = s->total_in_hi32 = 0;
	s->total_out_lo32 = s->total_out_hi32 = 0;
	return BZ_OK;
}

int
BZ2_bzCompress(bz_stream *s, int action)
{
	struct packer *p = s ? s->state : NULL;
	unsigned in, out;

	if (!p || action < BZ_RUN || action > BZ_FINISH)
		return BZ_PARAM_ERROR;
	if (p->done || (p->action != BZ_RUN && action != p->action))
		return BZ_SEQUENCE_ERROR;
	p->action = action;
	in = s->avail_in;
	out = s->avail_out;
	for (;;) {
		size_t n = p->out_n - p->out_at;

		if (n > s->avail_out)
			n = s->avail_out;
		if (n) {
			memcpy(s->next_out, p->out + p->out_at, n);
			p->out_at += n;
			count_out(s, (unsigned)n);
		}
		if (p->out_at < p->out_n)
			break;
		p->out_at = p->out_n = 0;
		if (p->ending) {
			p->done = true;
			return BZ_STREAM_END;
		}
		take(p, s);
		if (s->avail_in == 0 && action == BZ_RUN)
			break;
		/* The block is full, or this is the end of it. */
		if (!p->started) {
			p->started = true;
			put(p, 24, 'B' << 16 | 'Z' << 8 | 'h');
			put(p, 8, (uint32_t)('0' + p->level));
		}
		if (p->run)
			add_run(p);
		if (p->n && !write_block(p))
			return BZ_MEM_ERROR;
		if (s->avail_in)
			continue;
		if (action == BZ_FINISH) {
			put48(p, END_MAGIC);
			put(p, 16, p->total_crc >> 16);
			put(p, 16, p->total_crc & 0xffff);
			if (p->hold_n)
				put(p, 8 - p->hold_n, 0);
			p->ending = true;
		} else if (p->out_n == 0) {
			p->action = BZ_RUN;
			return BZ_RUN_OK;
		}
	}
	if (action == BZ_FLUSH)
		return BZ_FLUSH_OK;
	if (action == BZ_FINISH)
		return BZ_FINISH_OK;
	return in == s->avail_in && out == s->avail_out ? BZ_PARAM_ERROR : BZ_RUN_OK;
}

int
BZ2_bzCompressEnd(bz_stream *s)
{
	struct packer *p = s ? s->state : NULL;

	if (!p)
		return BZ_PARAM_ERROR;
	own_free(s, p->block);
	own_free(s, p->last);
	own_free(s, p->sort_room);
	own_free(s, p->out);
	own_free(s, p);
	s->state = NULL;
	return BZ_OK;
}

int
BZ2_bzBuffToBuffCompress(char *to, unsigned *to_n, char *from, unsigned from_n,
    int level, int verbosity, int work)
{
	bz_stream s;
	int e;

	if (!to || !to_n || !from)
		return BZ_PARAM_ERROR;
	memset(&s, 0, sizeof(s));
	if ((e = BZ2_bzCompressInit(&s, level, verbosity, work)) != BZ_OK)
		return e;
	s.next_in = from;
	s.avail_in = from_n;
	s.next_out = to;
	s.avail_out = *to_n;
	e = BZ2_bzCompress(&s, BZ_FINISH);
	(void)BZ2_bzCompressEnd(&s);
	if (e == BZ_FINISH_OK)
		return BZ_OUTBUFF_FULL;
	if (e != BZ_STREAM_END)
		return e;
	*to_n -= s.avail_out;
	return BZ_OK;
}
