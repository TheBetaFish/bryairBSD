/* SPDX-License-Identifier: 0BSD */
/* The format of compress(1): each code stands for an earlier one and another byte. They
 * come in groups of eight. What's left of a group is skipped when their size changes. */
#include "flow.h"

enum { CLEAR = 256, FIRST = 257, MOST = 16, CHECK = 10000 };

struct lzw {
	int bits, most, free, last;
	bool clears;
	uint8_t group[MOST + 4];
	int have, used;			/* Bits of the group */
	uint16_t before[1 << MOST];
	uint8_t byte[1 << MOST];
	uint8_t out[1 << 17];
};

static int
code_get(struct lzw *z, struct in *from)
{
	int at = z->used;

	if (at + z->bits > z->have) {
		memset(z->group, 0, sizeof(z->group));
		z->have = (int)in_read(from, z->group, (size_t)z->bits) * 8;
		at = 0;
		if (z->have < z->bits)
			return -1;
	}
	z->used = at + z->bits;
	return (int)(le32(z->group + at / 8) >> (at & 7)) & ((1 << z->bits) - 1);
}

static bool
lzw_more(struct in *in)
{
	struct lzw *z = in->state;
	struct in *from = in->from;
	size_t n = 0;

	if (!z->bits) {
		int c;

		(void)in_skip(from, 2);
		if ((c = in_byte(from)) < 0 || (c & 31) > MOST || (c & 31) < 9)
			goto bad;
		z->most = c & 31;
		z->clears = c & 0x80;
		z->bits = 9;
		z->free = z->clears ? FIRST : CLEAR;
		z->last = -1;
	}
	/* One code is 64 KB at most. */
	while (n <= sizeof(z->out) / 2) {
		int code, c;
		size_t end;

		if (z->free >= 1 << z->bits && z->bits < z->most) {
			z->bits++;
			z->have = z->used = 0;
		}
		if ((code = code_get(z, from)) < 0)
			break;
		if (code == CLEAR && z->clears) {
			z->bits = 9;
			z->have = z->used = 0;
			z->free = FIRST;
			z->last = -1;
			continue;
		}
		if (z->last < 0) {
			if (code > 255)
				goto bad;
			z->last = code;
			z->out[n++] = (uint8_t)code;
			continue;
		}
		if (code > z->free || (code == z->free && z->free == 1 << z->most))
			goto bad;
		/* It can be the one that's only known after it. */
		for (c = code == z->free ? z->last : code; c > 255;)
			c = z->before[c];
		if (z->free < 1 << z->most) {
			z->before[z->free] = (uint16_t)z->last;
			z->byte[z->free++] = (uint8_t)c;
		}
		n++;
		for (c = code; c > 255; c = z->before[c])
			n++;
		end = n;
		for (c = code; c > 255; c = z->before[c])
			z->out[--end] = z->byte[c];
		z->out[--end] = (uint8_t)c;
		z->last = code;
	}
	in->p = z->out;
	in->n = n;
	if (!n && from->error)
		in->error = from->error;
	return n > 0;
bad:
	in->error = from->error ? from->error : "the compressed data is damaged";
	return false;
}

struct in *
in_compress(struct in *from)
{
	return in_new(from, "compress (.Z)", lzw_more, NULL, sizeof(struct lzw));
}

/* ---- Writing ---- */

enum { SLOTS = 1 << 17 };

struct pack {
	struct out *to;
	int bits, free, last, in_group;
	uint64_t hold;
	int hold_n, group_bytes;
	uint64_t in, out, check;
	double best;
	uint32_t key[SLOTS];		/* (code << 8 | byte) + 1, or 0 */
	uint16_t code[SLOTS];
};

static void
put(struct pack *z, int code)
{
	z->hold |= (uint64_t)code << z->hold_n;
	z->hold_n += z->bits;
	z->in_group = (z->in_group + 1) & 7;
	for (; z->hold_n >= 8; z->hold_n -= 8, z->hold >>= 8) {
		uint8_t b = (uint8_t)z->hold;

		out_write(z->to, &b, 1);
		z->group_bytes++;
		z->out++;
	}
	if (!z->in_group)
		z->group_bytes = 0;
}

static void
fill_group(struct pack *z)
{
	if (z->in_group) {
		if (z->hold_n) {
			uint8_t b = (uint8_t)z->hold;

			out_write(z->to, &b, 1);
			z->group_bytes++;
		}
		out_zeros(z->to, (uint64_t)(z->bits - z->group_bytes));
	}
	z->hold = 0;
	z->hold_n = z->in_group = z->group_bytes = 0;
}

static void
lzw_write(struct out *out, const uint8_t *p, size_t n)
{
	struct pack *z = out->state;

	for (; n; p++, n--) {
		uint32_t key, slot;

		z->in++;
		if (z->last < 0) {
			z->last = *p;
			continue;
		}
		key = ((uint32_t)z->last << 8 | *p) + 1;
		for (slot = key * 2654435761u >> 15; z->key[slot] &&
		    z->key[slot] != key; slot = (slot + 1) % SLOTS)
			;
		if (z->key[slot]) {
			z->last = z->code[slot];
			continue;
		}
		put(z, z->last);
		z->last = *p;
		if (z->free >= 1 << z->bits && z->bits < MOST) {
			fill_group(z);
			z->bits++;
		}
		if (z->free < 1 << MOST) {
			z->key[slot] = key;
			z->code[slot] = (uint16_t)z->free++;
		} else if (z->in >= z->check) {
			/* All codes are used. If they don't fit any more, start anew. */
			double now = (double)z->in / (double)(z->out + 1);

			z->check = z->in + CHECK;
			if (now >= z->best)
				z->best = now;
			else {
				put(z, CLEAR);
				fill_group(z);
				memset(z->key, 0, sizeof(z->key));
				z->bits = 9;
				z->free = FIRST;
				z->best = 0;
			}
		}
	}
}

static void
lzw_finish(struct out *out)
{
	struct pack *z = out->state;

	if (z->last >= 0)
		put(z, z->last);
	if (z->hold_n) {
		uint8_t b = (uint8_t)z->hold;

		out_write(z->to, &b, 1);
	}
}

struct out *
out_compress(struct out *to)
{
	struct out *out = out_new(to, lzw_write, lzw_finish, sizeof(struct pack));
	struct pack *z = out->state;

	z->to = to;
	z->bits = 9;
	z->free = FIRST;
	z->last = -1;
	out_write(to, "\x1f\x9d\x90", 3);
	return out;
}
