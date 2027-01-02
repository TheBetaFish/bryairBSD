/* SPDX-License-Identifier: 0BSD */
/* The format of lz4(1), from the description of its frames and blocks */
#include "flow.h"

enum {
	MAGIC = 0x184d2204, OLD = 0x184c2102, OTHER = 0x184d2a50,
	FAR = 1 << 16, MOST = 1 << 22, HASH = 14, OLD_MOST = 1 << 23
};

/* ---- Reading ---- */

struct lz4 {
	bool open, old, any, block_sum, sum;
	size_t most;
	struct xxh hash;
	size_t at;
	uint8_t out[FAR + OLD_MOST];
};

/* Unpacks a block to where out is. Returns its size, or 0 if it's damaged. */
static size_t
block_open(struct lz4 *z, const uint8_t *p, size_t n, size_t room)
{
	const uint8_t *end = p + n;
	uint8_t *start = z->out + z->at, *to = start, *stop = start + room;

	for (;;) {
		size_t size, far;
		int head, more;

		if (p == end)
			return 0;
		head = *p++;
		size = (size_t)(head >> 4);
		if (size == 15)
			do {
				if (p == end)
					return 0;
				size += (size_t)(more = *p++);
			} while (more == 255);
		if (size > (size_t)(end - p) || size > (size_t)(stop - to))
			return 0;
		memcpy(to, p, size);
		to += size;
		p += size;
		if (p == end)
			return (size_t)(to - start);
		if (end - p < 2)
			return 0;
		far = le16(p);
		p += 2;
		size = (size_t)(head & 15);
		if (size == 15)
			do {
				if (p == end)
					return 0;
				size += (size_t)(more = *p++);
			} while (more == 255);
		size += 4;
		if (!far || far > (size_t)(to - z->out) || size > (size_t)(stop - to))
			return 0;
		if (far >= size) {
			memcpy(to, to - far, size);
			to += size;
		} else
			for (; size; size--, to++)
				*to = to[-(ptrdiff_t)far];
	}
}

/* Returns 1 when there's another file, 0 at the end, and -1 if it's damaged. */
static int
head_open(struct lz4 *z, struct in *from)
{
	uint8_t head[15];
	uint32_t magic;
	size_t n;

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
	if (magic != MAGIC && magic != OLD)
		return z->any ? 0 : -1;
	in_pass(from, 4);
	z->any = z->open = true;
	z->old = magic == OLD;
	z->at = 0;
	z->most = OLD_MOST;
	z->sum = z->block_sum = false;
	if (z->old)
		return 1;
	if (in_read(from, head, 2) != 2 || head[0] >> 6 != 1 || (head[1] >> 4 & 7) < 4)
		return -1;
	z->block_sum = head[0] >> 4 & 1;
	z->sum = head[0] >> 2 & 1;
	z->most = (size_t)1 << (8 + 2 * (head[1] >> 4 & 7));
	n = (head[0] & 8 ? 8 : 0) + (head[0] & 1 ? 4 : 0);
	if (in_read(from, head + 2, n + 1) != n + 1)
		return -1;
	xxh_start(&z->hash, 4);
	xxh_add(&z->hash, head, n + 2);
	if ((xxh_end(&z->hash) >> 8 & 255) != head[n + 2])
		return -1;
	xxh_start(&z->hash, 4);
	return 1;
}

static bool
lz4_more(struct in *in)
{
	struct lz4 *z = in->state;
	struct in *from = in->from;
	uint32_t head;
	size_t n;

again:
	if (!z->open) {
		int e = head_open(z, from);

		if (e < 0)
			goto bad;
		if (!e)
			return false;
	}
	if (!in_look(from, 4)) {
		if (z->old && !from->n)
			return false;
		goto bad;
	}
	head = le32(from->p);
	if (z->old && (head == MAGIC || head == OLD || (head & ~15u) == OTHER)) {
		z->open = false;
		goto again;
	}
	in_pass(from, 4);
	if (!head && !z->old) {
		z->open = false;
		if (z->sum) {
			if (!in_look(from, 4) || le32(from->p) != xxh_end(&z->hash))
				goto bad;
			in_pass(from, 4);
		}
		goto again;
	}
	n = z->old ? head : head & 0x7fffffff;
	if (n > z->most + z->most / 128 + 64 || !in_look(from, n))
		goto bad;
	if (z->at > FAR) {
		memmove(z->out, z->out + z->at - FAR, FAR);
		z->at = FAR;
	}
	if (!z->old && head >> 31) {
		if (n > z->most)
			goto bad;
		memcpy(z->out + z->at, from->p, n);
		in->n = n;
	} else if (!(in->n = block_open(z, from->p, n, z->most)))
		goto bad;
	in_pass(from, n);
	if (z->block_sum && in_skip(from, 4) != 4)
		goto bad;
	in->p = z->out + z->at;
	z->at += in->n;
	if (z->sum)
		xxh_add(&z->hash, in->p, in->n);
	return true;
bad:
	in->error = from->error ? from->error : "the lz4 data is damaged";
	return false;
}

struct in *
in_lz4(struct in *from)
{
	return in_new(from, "lz4", lz4_more, NULL, sizeof(struct lz4));
}

/* ---- Writing ---- */

struct pack {
	struct out *to;
	int tries;
	struct xxh hash;
	size_t n;
	int32_t head[1 << HASH], before[FAR];
	uint8_t text[MOST + 16], out[MOST + 16];
};

static size_t
put_size(uint8_t *to, size_t size)
{
	size_t n = 0;

	for (; size >= 255; size -= 255)
		to[n++] = 255;
	to[n++] = (uint8_t)size;
	return n;
}

static size_t
put_part(uint8_t *to, const uint8_t *p, size_t plain, size_t size, size_t far)
{
	uint8_t *head = to++;

	*head = (uint8_t)((plain < 15 ? plain : 15) << 4);
	if (plain >= 15)
		to += put_size(to, plain - 15);
	memcpy(to, p, plain);
	to += plain;
	if (size) {
		to_le(to, far, 2);
		to += 2;
		size -= 4;
		*head |= (uint8_t)(size < 15 ? size : 15);
		if (size >= 15)
			to += put_size(to, size - 15);
	}
	return (size_t)(to - head);
}

/* Returns 0 if it doesn't get smaller. */
static size_t
block_make(struct pack *z)
{
	const uint8_t *p = z->text;
	size_t at = 0, plain = 0, n = 0;

	memset(z->head, 0xff, sizeof(z->head));
	/* The last 5 bytes are always as they are, and nothing starts in the last 12. */
	while (z->n > 12 && at < z->n - 12) {
		uint32_t h = le32(p + at) * 2654435761u >> (32 - HASH);
		size_t best = 0, far = 0;
		int32_t i = z->head[h];

		for (int tries = z->tries; i >= 0 && at - (size_t)i < FAR && tries--;) {
			if (le32(p + i) == le32(p + at)) {
				size_t k = 4;

				while (at + k < z->n - 5 && p[(size_t)i + k] ==
				    p[at + k])
					k++;
				if (k > best) {
					best = k;
					far = at - (size_t)i;
				}
			}
			if (z->before[i % FAR] >= i)
				break;
			i = z->before[i % FAR];
		}
		z->before[at % FAR] = z->head[h];
		z->head[h] = (int32_t)at;
		if (!best) {
			/* Go faster through what can't be packed. */
			at += z->tries > 1 ? 1 : 1 + (at - plain) / 64;
			continue;
		}
		if (n + (at - plain) + (at - plain) / 255 + best / 255 + 16 >= z->n)
			return 0;
		n += put_part(z->out + n, p + plain, at - plain, best, far);
		for (size_t k = at + 1; z->tries > 1 && k < at + best &&
		    k < z->n - 12; k++) {
			h = le32(p + k) * 2654435761u >> (32 - HASH);
			z->before[k % FAR] = z->head[h];
			z->head[h] = (int32_t)k;
		}
		plain = at += best;
	}
	if (n + (z->n - plain) + (z->n - plain) / 255 + 16 >= z->n)
		return 0;
	return n + put_part(z->out + n, p + plain, z->n - plain, 0, 0);
}

static void
give(struct pack *z)
{
	size_t n = block_make(z);
	uint8_t head[4];

	xxh_add(&z->hash, z->text, z->n);
	to_le(head, n ? n : z->n | 0x80000000, 4);
	out_write(z->to, head, 4);
	out_write(z->to, n ? z->out : z->text, n ? n : z->n);
	z->n = 0;
}

static void
lz4_write(struct out *out, const uint8_t *p, size_t n)
{
	struct pack *z = out->state;

	while (n) {
		size_t k = MOST - z->n < n ? MOST - z->n : n;

		memcpy(z->text + z->n, p, k);
		z->n += k;
		p += k;
		n -= k;
		if (z->n == MOST)
			give(z);
	}
}

static void
lz4_finish(struct out *out)
{
	struct pack *z = out->state;
	uint8_t end[8] = { 0 };

	if (z->n)
		give(z);
	to_le(end + 4, xxh_end(&z->hash), 4);
	out_write(z->to, end, 8);
}

struct out *
out_lz4(struct out *to, int level)
{
	struct out *out = out_new(to, lz4_write, lz4_finish, sizeof(struct pack));
	struct pack *z = out->state;
	/* Blocks of 4 MB that don't need each other, with a sum over all of it */
	uint8_t head[7] = { 0x04, 0x22, 0x4d, 0x18, 0x64, 0x70, 0 };

	z->to = to;
	z->tries = level < 3 ? 1 : 1 << (level - 1);
	xxh_start(&z->hash, 4);
	xxh_add(&z->hash, head + 4, 2);
	head[6] = (uint8_t)(xxh_end(&z->hash) >> 8);
	xxh_start(&z->hash, 4);
	out_write(to, head, 7);
	return out;
}
