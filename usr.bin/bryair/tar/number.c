/* SPDX-License-Identifier: 0BSD */
#include "flow.h"

/* Eight bytes at a time, as Intel's paper on "slicing" has it */
uint32_t
crc32_add(uint32_t crc, const void *data, size_t n)
{
	static uint32_t t[8][256];
	const uint8_t *p = data;

	if (!t[0][1])
		for (uint32_t i = 0; i < 256; i++) {
			uint32_t c = i;

			for (int k = 0; k < 8; k++)
				c = c >> 1 ^ (c & 1 ? 0xedb88320 : 0);
			t[0][i] = c;
		}
	if (!t[7][1])
		for (uint32_t i = 0; i < 256; i++)
			for (int k = 1; k < 8; k++)
				t[k][i] = t[k - 1][i] >> 8 ^ t[0][t[k - 1][i] & 255];
	crc = ~crc;
	for (; n >= 8; p += 8, n -= 8) {
		uint32_t a = le32(p) ^ crc, b = le32(p + 4);

		crc = t[7][a & 255] ^ t[6][a >> 8 & 255] ^ t[5][a >> 16 & 255] ^
		    t[4][a >> 24] ^ t[3][b & 255] ^ t[2][b >> 8 & 255] ^
		    t[1][b >> 16 & 255] ^ t[0][b >> 24];
	}
	while (n--)
		crc = crc >> 8 ^ t[0][(crc ^ *p++) & 255];
	return ~crc;
}

/* XXH32 and XXH64 as their specification has them, with a seed of 0. They're the same
 * but for the size of their numbers. */
#define TURN(x, by) ((x) << (by) | (x) >> (sizeof(x) * 8 - (by)))

static const uint32_t a4 = 0x9e3779b1, b4 = 0x85ebca77, c4 = 0xc2b2ae3d,
    d4 = 0x27d4eb2f, e4 = 0x165667b1;
static const uint64_t a8 = 0x9e3779b185ebca87, b8 = 0xc2b2ae3d27d4eb4f,
    c8 = 0x165667b19e3779f9, d8 = 0x85ebca77c2b2ae63, e8 = 0x27d4eb2f165667c5;

void
xxh_start(struct xxh *h, int size)
{
	memset(h, 0, sizeof(*h));
	h->size = size;
	h->v[0] = size == 4 ? a4 + b4 : a8 + b8;
	h->v[1] = size == 4 ? b4 : b8;
	h->v[3] = size == 4 ? 0u - a4 : 0u - a8;
}

static void
xxh_part(struct xxh *h, const uint8_t *p)
{
	for (int i = 0; i < 4; i++, p += h->size)
		if (h->size == 4) {
			uint32_t v = (uint32_t)h->v[i] + le32(p) * b4;

			h->v[i] = TURN(v, 13) * a4;
		} else {
			uint64_t v = h->v[i] + le64(p) * b8;

			h->v[i] = TURN(v, 31) * a8;
		}
}

void
xxh_add(struct xxh *h, const void *data, size_t n)
{
	const uint8_t *p = data;
	size_t part = (size_t)h->size * 4, have = h->n % part;

	h->n += n;
	if (have) {
		size_t k = part - have < n ? part - have : n;

		memcpy(h->rest + have, p, k);
		p += k;
		n -= k;
		if (have + k < part)
			return;
		xxh_part(h, h->rest);
	}
	for (; n >= part; p += part, n -= part)
		xxh_part(h, p);
	memcpy(h->rest, p, n);
}

/* The lowest 32 bits of it */
uint32_t
xxh_end(struct xxh *s)
{
	const uint8_t *p = s->rest;
	size_t left = s->n % ((size_t)s->size * 4);
	const uint64_t *v = s->v;

	if (s->size == 4) {
		uint32_t h = e4, w[4];

		for (int i = 0; i < 4; i++)
			w[i] = (uint32_t)v[i];
		if (s->n >= 16)
			h = TURN(w[0], 1) + TURN(w[1], 7) + TURN(w[2], 12) +
			    TURN(w[3], 18);
		h += (uint32_t)s->n;
		for (; left >= 4; left -= 4, p += 4) {
			h += le32(p) * c4;
			h = TURN(h, 17) * d4;
		}
		while (left--) {
			h += *p++ * e4;
			h = TURN(h, 11) * a4;
		}
		h = (h ^ h >> 15) * b4;
		h = (h ^ h >> 13) * c4;
		return h ^ h >> 16;
	} else {
		uint64_t h = e8, w;

		if (s->n >= 32) {
			h = TURN(v[0], 1) + TURN(v[1], 7) + TURN(v[2], 12) +
			    TURN(v[3], 18);
			for (int i = 0; i < 4; i++) {
				w = v[i] * b8;
				h = (h ^ TURN(w, 31) * a8) * a8 + d8;
			}
		}
		h += s->n;
		for (; left >= 8; left -= 8, p += 8) {
			w = le64(p) * b8;
			h ^= TURN(w, 31) * a8;
			h = TURN(h, 27) * a8 + d8;
		}
		if (left >= 4) {
			h ^= le32(p) * a8;
			h = TURN(h, 23) * b8 + c8;
			left -= 4;
			p += 4;
		}
		while (left--) {
			h ^= *p++ * e8;
			h = TURN(h, 11) * a8;
		}
		h = (h ^ h >> 33) * b8;
		h = (h ^ h >> 29) * c8;
		return (uint32_t)(h ^ h >> 32);
	}
}
