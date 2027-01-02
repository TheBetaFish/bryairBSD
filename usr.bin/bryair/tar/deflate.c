/* SPDX-License-Identifier: 0BSD */
/* Packing for gzip and zip files: RFC 1951 and RFC 1952 */
#include <stdlib.h>
#include <time.h>

#include "flow.h"

enum {
	FAR = 32768, FRESH = 1 << 17, LONGEST = 258, TOKENS = 1 << 15,
	HASH = 15, HASH3 = 13, LETTERS = 286, PLACES = 30
};

struct deflate {
	struct out *to;
	uint64_t hold;
	int hold_n;

	int tries, good;		/* How hard it looks, and when it's content */
	bool lazy, gzip;
	uint32_t crc;

	size_t start, n;		/* What's still to be packed in text */
	int32_t head[1 << HASH], head3[1 << HASH3], before[FAR];
	uint32_t token[TOKENS];		/* A byte, or size << 16 | distance */
	int tokens;
	size_t block;			/* Where the tokens start in text */
	int often[LETTERS], often_far[PLACES];

	uint8_t out[1 << 16];
	size_t out_n;
	uint8_t text[FAR + FRESH + 8];
};

/* ---- Bits ---- */

static void
put(struct deflate *z, uint32_t v, int n)
{
	z->hold |= (uint64_t)v << z->hold_n;
	z->hold_n += n;
	while (z->hold_n >= 8) {
		z->out[z->out_n++] = (uint8_t)z->hold;
		z->hold >>= 8;
		z->hold_n -= 8;
		if (z->out_n == sizeof(z->out)) {
			out_write(z->to, z->out, z->out_n);
			z->out_n = 0;
		}
	}
}

/* ---- Codes ---- */

/* The best lengths if none may be longer than most. What's never used gets none. */
static void
code_lengths(const int *often, int n, int most, uint8_t *length)
{
	int weight[LETTERS], order[LETTERS], up[LETTERS * 2], used = 0;
	long sum[LETTERS * 2];
	uint8_t deep[LETTERS * 2];

	memset(length, 0, (size_t)n);
	for (int i = 0; i < n; i++)
		if ((weight[i] = often[i]))
			order[used++] = i;
	if (used < 2) {
		/* Some programs want two codes, so there are always two. */
		length[used ? order[0] : 0] = 1;
		length[used && order[0] == 0] = 1;
		return;
	}
	for (;;) {
		int leaf = 0, tree = used, nodes = used, longest = 0;

		for (int i = 1; i < used; i++) {
			int k = i, s = order[i];

			for (; k > 0 && weight[order[k - 1]] > weight[s]; k--)
				order[k] = order[k - 1];
			order[k] = s;
		}
		for (int i = 0; i < used; i++)
			sum[i] = weight[order[i]];
		for (; nodes < 2 * used - 1; nodes++) {
			sum[nodes] = 0;
			for (int k = 0; k < 2; k++) {
				int small = leaf < used && (tree >= nodes ||
				    sum[leaf] <= sum[tree]) ? leaf++ : tree++;

				sum[nodes] += sum[small];
				up[small] = nodes;
			}
		}
		deep[nodes - 1] = 0;
		for (int i = nodes - 2; i >= 0; i--) {
			deep[i] = (uint8_t)(deep[up[i]] + 1);
			if (i < used) {
				length[order[i]] = deep[i];
				if (deep[i] > longest)
					longest = deep[i];
			}
		}
		if (longest <= most)
			return;
		for (int i = 0; i < used; i++)
			weight[order[i]] = weight[order[i]] / 2 + 1;
	}
}

/* Codes go out with the first bit first, so they're turned around. */
static void
codes(const uint8_t *length, int n, uint16_t *code)
{
	int next = 0;

	for (int len = 1; len <= 15; len++, next <<= 1)
		for (int i = 0; i < n; i++)
			if (length[i] == len) {
				int back = 0;

				for (int bit = 0; bit < len; bit++)
					back |= (next >> bit & 1) << (len - 1 - bit);
				code[i] = (uint16_t)back;
				next++;
			}
}

/* The symbol for a size or a distance, and the bits that come after it */
static inline int
size_code(int size, int *more, int *rest)
{
	int v = size - 3, n = 0;

	*more = *rest = 0;
	if (size == LONGEST)
		return 285;
	if (v < 8)
		return 257 + v;
	while (v >> (n + 3))
		n++;
	*more = n;			/* v is 1xx and n bits. */
	*rest = v & ((1 << n) - 1);
	return 257 + n * 4 + (v >> n);
}

static inline int
place_code(int far, int *more, int *rest)
{
	int v = far - 1, n = 0;

	*more = *rest = 0;
	if (v < 4)
		return v;
	n = 30 - __builtin_clz((unsigned)v);
	*more = n;
	*rest = v & ((1 << n) - 1);
	return n * 2 + (v >> n);
}

/* ---- Blocks ---- */

static void
write_tokens(struct deflate *z, const uint8_t *length, int letters,
    const uint8_t *far_length)
{
	uint16_t code[288] = { 0 }, far_code[32] = { 0 };

	codes(length, letters, code);
	codes(far_length, PLACES, far_code);
	for (int i = 0; i < z->tokens; i++) {
		int size = (int)(z->token[i] >> 16), s, more = 0, rest = 0;

		if (!size) {
			s = (int)z->token[i];
			put(z, code[s], length[s]);
			continue;
		}
		s = size_code(size, &more, &rest);
		put(z, code[s] | (uint32_t)rest << length[s], length[s] + more);
		s = place_code((int)(z->token[i] & 0xffff), &more, &rest);
		put(z, far_code[s] | (uint32_t)rest << far_length[s],
		    far_length[s] + more);
	}
	put(z, code[256], length[256]);
}

static void
write_block(struct deflate *z, size_t end, bool last)
{
	static const uint8_t order[19] = {
		16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
	};
	uint8_t length[LETTERS], far_length[PLACES], all[LETTERS + PLACES];
	uint8_t step[LETTERS + PLACES], extra[LETTERS + PLACES], step_length[19];
	uint8_t fixed[288], fixed_far[PLACES];
	int step_often[19] = { 0 }, steps = 0, letters = LETTERS, places = PLACES, n = 19;
	uint16_t step_code[19] = { 0 };
	long cost = 17, fixed_cost = 3, size = (long)(end - z->block);

	z->often[256]++;
	code_lengths(z->often, LETTERS, 15, length);
	code_lengths(z->often_far, PLACES, 15, far_length);
	while (letters > 257 && !length[letters - 1])
		letters--;
	while (places > 1 && !far_length[places - 1])
		places--;
	memcpy(all, length, (size_t)letters);
	memcpy(all + letters, far_length, (size_t)places);
	/* The lengths themselves are packed, too. */
	for (int i = 0; i < letters + places;) {
		int run = 1, v = all[i];

		while (i + run < letters + places && all[i + run] == v)
			run++;
		i += run;
		if (v) {
			step[steps++] = (uint8_t)v;
			run--;
			for (int k; run >= 3; run -= k) {
				k = run > 6 ? 6 : run;
				step[steps] = 16;
				extra[steps++] = (uint8_t)(k - 3);
			}
		} else
			for (int k; run >= 3; run -= k) {
				k = run > 138 ? 138 : run;
				step[steps] = k > 10 ? 18 : 17;
				extra[steps++] = (uint8_t)(k - (k > 10 ? 11 : 3));
			}
		while (run-- > 0)
			step[steps++] = (uint8_t)v;
	}
	for (int i = 0; i < steps; i++)
		step_often[step[i]]++;
	code_lengths(step_often, 19, 7, step_length);
	codes(step_length, 19, step_code);
	while (n > 4 && !step_length[order[n - 1]])
		n--;

	for (int i = 0; i < 288; i++)
		fixed[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
	memset(fixed_far, 5, sizeof(fixed_far));
	cost += 3 * n + 2 * step_often[16] + 3 * step_often[17] + 7 * step_often[18];
	for (int i = 0; i < 19; i++)
		cost += (long)step_often[i] * step_length[i];
	for (int i = 0; i < LETTERS; i++) {
		cost += (long)z->often[i] * length[i];
		fixed_cost += (long)z->often[i] * fixed[i];
	}
	for (int i = 0; i < PLACES; i++) {
		cost += (long)z->often_far[i] * far_length[i];
		fixed_cost += (long)z->often_far[i] * 5;
	}
	for (int i = 265; i < 285; i++) {	/* The bits after the symbols */
		cost += (long)z->often[i] * ((i - 261) / 4);
		fixed_cost += (long)z->often[i] * ((i - 261) / 4);
	}
	for (int i = 4; i < PLACES; i++) {
		cost += (long)z->often_far[i] * (i / 2 - 1);
		fixed_cost += (long)z->often_far[i] * (i / 2 - 1);
	}

	if (size * 8 + 42 * (size / 65535 + 1) < (cost < fixed_cost ? cost :
	    fixed_cost)) {		/* It can't be packed. */
		size_t at = z->block;

		do {
			size_t k = end - at < 65535 ? end - at : 65535;

			put(z, last && at + k == end, 1);
			put(z, 0, 2);
			if (z->hold_n)
				put(z, 0, 8 - z->hold_n);
			put(z, (uint32_t)k, 16);
			put(z, (uint32_t)~k & 0xffff, 16);
			out_write(z->to, z->out, z->out_n);
			z->out_n = 0;
			out_write(z->to, z->text + at, k);
			at += k;
		} while (at < end);
	} else if (fixed_cost <= cost) {
		put(z, last, 1);
		put(z, 1, 2);
		write_tokens(z, fixed, 288, fixed_far);
	} else {
		put(z, last, 1);
		put(z, 2, 2);
		put(z, (uint32_t)letters - 257, 5);
		put(z, (uint32_t)places - 1, 5);
		put(z, (uint32_t)n - 4, 4);
		for (int i = 0; i < n; i++)
			put(z, step_length[order[i]], 3);
		for (int i = 0; i < steps; i++) {
			put(z, step_code[step[i]], step_length[step[i]]);
			if (step[i] >= 16)
				put(z, extra[i], step[i] == 16 ? 2 :
				    step[i] == 17 ? 3 : 7);
		}
		write_tokens(z, length, LETTERS, far_length);
	}
	z->tokens = 0;
	z->block = end;
	memset(z->often, 0, sizeof(z->often));
	memset(z->often_far, 0, sizeof(z->often_far));
}

/* ---- Looking for what was there before ---- */

static inline uint32_t
hash4(const uint8_t *p)
{
	return le32(p) * 2654435761u >> (32 - HASH);
}

static inline uint32_t
hash3(const uint8_t *p)
{
	return (le32(p) << 8) * 506832829u >> (32 - HASH3);
}

static inline void
remember(struct deflate *z, size_t at)
{
	uint32_t h = hash4(z->text + at);

	z->before[at % FAR] = z->head[h];
	z->head[h] = z->head3[hash3(z->text + at)] = (int32_t)at;
}

static inline int
same(const uint8_t *a, const uint8_t *b, int most)
{
	int n = 0;

	for (; n + 8 <= most; n += 8) {
		uint64_t d = le64(a + n) ^ le64(b + n);

		if (d)
			return n + __builtin_ctzll(d) / 8;
	}
	while (n < most && a[n] == b[n])
		n++;
	return n;
}

/* The longest that's longer than best. Returns its size, or best. */
static int
find(const struct deflate *z, size_t at, int best, int tries, int *far)
{
	const uint8_t *p = z->text + at;
	int most = z->n - at < LONGEST ? (int)(z->n - at) : LONGEST, n;
	int32_t i;

	if (best >= most)
		return best;
	if (best < 3 && (i = z->head3[hash3(p)]) >= 0 && at - (size_t)i <= 4096 &&
	    (n = same(p, z->text + i, most)) > best && n >= 3) {
		best = n;
		*far = (int)(at - (size_t)i);
		if (n == most)
			return n;
	}
	for (i = z->head[hash4(p)]; i >= 0 && at - (size_t)i <= FAR && tries-- > 0;
	    i = z->before[i % FAR]) {
		const uint8_t *q = z->text + i;

		if (q[best] == p[best] && (n = same(p, q, most)) > best) {
			best = n;
			*far = (int)(at - (size_t)i);
			if (n >= z->good || n == most)
				break;
		}
		if (z->before[i % FAR] >= i)
			break;
	}
	return best;
}

static void
add(struct deflate *z, uint32_t token, size_t end)
{
	int more, rest, size = (int)(token >> 16);

	z->token[z->tokens++] = token;
	if (size) {
		z->often[size_code(size, &more, &rest)]++;
		z->often_far[place_code((int)(token & 0xffff), &more, &rest)]++;
	} else
		z->often[token]++;
	if (z->tokens == TOKENS)
		write_block(z, end, false);
}

static void
pack(struct deflate *z, bool last)
{
	size_t at = z->start, end = z->n;
	int size = 0, far = 0;

	z->block = at;
	memset(z->text + end, 0, 8);
	while (at < end) {
		int next = 0, next_far = 0;

		if (!size)
			size = find(z, at, 2, z->tries, &far);
		if (at + 4 <= end)
			remember(z, at);
		if (size < 3) {
			add(z, z->text[at], at + 1);
			at++;
			size = 0;
			continue;
		}
		/* Would it be better from the next byte on? */
		if (z->lazy && size < z->good && at + 1 < end)
			next = find(z, at + 1, size, size >= 32 ? z->tries / 4 :
			    z->tries, &next_far);
		if (next > size) {
			add(z, z->text[at], at + 1);
			at++;
			size = next;
			far = next_far;
			continue;
		}
		for (size_t i = at + 1; i < at + (size_t)size && i + 4 <= end; i++)
			remember(z, i);
		at += (size_t)size;
		add(z, (uint32_t)size << 16 | (uint32_t)far, at);
		size = 0;
	}
	if (last || z->tokens)
		write_block(z, end, last);

	if (end > FAR) {		/* Make room. */
		int32_t gone = (int32_t)((end - FAR) & ~(size_t)(FAR - 1));
		size_t keep = end - (size_t)gone;

		/* It goes by a multiple of FAR, so that before[] stays as it is. */
		memmove(z->text, z->text + gone, keep);
		for (size_t i = 0; i < KNOWN(z->head); i++)
			z->head[i] = z->head[i] >= gone ? z->head[i] - gone : -1;
		for (size_t i = 0; i < KNOWN(z->head3); i++)
			z->head3[i] = z->head3[i] >= gone ? z->head3[i] - gone : -1;
		for (size_t i = 0; i < FAR; i++)
			z->before[i] = z->before[i] >= gone ? z->before[i] - gone :
			    -1;
		z->n = keep;
	}
	z->start = z->n;
}

static void
deflate_write(struct out *out, const uint8_t *p, size_t n)
{
	struct deflate *z = out->state;

	if (z->gzip)
		z->crc = crc32_add(z->crc, p, n);
	while (n) {
		size_t k = FAR + FRESH - z->n;

		if (k > n)
			k = n;
		memcpy(z->text + z->n, p, k);
		z->n += k;
		p += k;
		n -= k;
		if (z->n == FAR + FRESH)
			pack(z, false);
	}
}

static void
deflate_finish(struct out *out)
{
	struct deflate *z = out->state;

	pack(z, true);
	if (z->hold_n)
		put(z, 0, 8 - z->hold_n);
	if (z->gzip) {
		put(z, z->crc & 0xffff, 16);
		put(z, z->crc >> 16, 16);
		put(z, (uint32_t)out->n & 0xffff, 16);
		put(z, (uint32_t)out->n >> 16, 16);
	}
	out_write(z->to, z->out, z->out_n);
}

struct out *
out_deflate(struct out *to, int level)
{
	static const short how[10][2] = {
		{ 0, 0 }, { 4, 16 }, { 8, 32 }, { 16, 64 }, { 16, 64 }, { 32, 96 },
		{ 96, 128 }, { 256, 258 }, { 1024, 258 }, { 4096, 258 }
	};
	struct out *out = out_new(to, deflate_write, deflate_finish,
	    sizeof(struct deflate));
	struct deflate *z = out->state;

	z->to = to;
	z->tries = how[level][0];
	z->good = how[level][1];
	z->lazy = level > 3;
	memset(z->head, 0xff, sizeof(z->head));
	memset(z->head3, 0xff, sizeof(z->head3));
	memset(z->before, 0xff, sizeof(z->before));
	return out;
}

struct out *
out_gzip(struct out *to, int level, bool with_time)
{
	struct out *out = out_deflate(to, level);
	struct deflate *z = out->state;
	uint8_t head[10] = { 0x1f, 0x8b, 8, 0, 0, 0, 0, 0, 0, 3 };

	z->gzip = true;
	to_le(head + 4, with_time ? (uint64_t)time(NULL) : 0, 4);
	head[8] = level == 9 ? 2 : level == 1 ? 4 : 0;
	out_write(to, head, sizeof(head));
	return out;
}
