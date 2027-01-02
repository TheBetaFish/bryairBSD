/* SPDX-License-Identifier: 0BSD */
/* Bits out of a flow, with the lowest one of each byte first */
#ifndef BITS_H
#define BITS_H

#include "flow.h"

struct bits {
	struct in *in;
	uint64_t hold;
	int n;
	int made_up;			/* How many of these aren't there */
};

/* After this there are at least 32. Those beyond the end are zeros. */
static inline void
bits_fill(struct bits *b)
{
	struct in *in = b->in;

	if (b->n >= 32)
		return;
	if (in->n >= 4 || in_look_on(in, 4)) {
		b->hold |= (uint64_t)le32(in->p) << b->n;
		b->n += 32;
		in_pass(in, 4);
		return;
	}
	for (; in->n; b->n += 8) {
		b->hold |= (uint64_t)*in->p << b->n;
		in_pass(in, 1);
	}
	if (b->n < 32) {
		b->made_up += 32;
		b->n += 32;
	}
}

static inline uint32_t
bits_take(struct bits *b, int n)
{
	uint32_t v = (uint32_t)(b->hold & ((UINT64_C(1) << n) - 1));

	b->hold >>= n;
	b->n -= n;
	return v;
}

static inline uint32_t
bits_get(struct bits *b, int n)
{
	bits_fill(b);
	return bits_take(b, n);
}

/* Were there fewer than were used? */
static inline bool
bits_over(const struct bits *b)
{
	return b->n < b->made_up;
}

/* Gives whole bytes back, and drops the rest of the one that's begun. */
static inline void
bits_end(struct bits *b)
{
	int real = b->n - b->made_up;

	if (real >= 8) {
		b->in->p -= real / 8;
		b->in->n += (size_t)(real / 8);
	}
	b->n = b->made_up = 0;
	b->hold = 0;
}

#endif
