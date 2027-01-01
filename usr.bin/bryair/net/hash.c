/* SPDX-License-Identifier: 0BSD */
/* SHA-1 and SHA-2 from FIPS 180-4, MD5 from RFC 1321, HMAC from RFC 2104, HKDF
 * from RFC 5869, PBKDF2 from RFC 8018 */
#include "crypto.h"
#include "roots.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void
wipe(void *p, size_t n)
{
	volatile uint8_t *q = p;

	while (n-- > 0)
		*q++ = 0;
}

bool
same_secret(const void *a, const void *b, size_t n)
{
	const uint8_t *p = a, *q = b;
	uint8_t differs = 0;

	while (n-- > 0)
		differs |= *p++ ^ *q++;
	return differs == 0;
}

void
random_bytes(void *p, size_t n)
{
	uint8_t *q = p;
	size_t k;
	bool ok = true;

	/* 256 at a time is the most. Going on without would be the worst. */
	for (; ok && n > 0; n -= k, q += k) {
		k = n < 256 ? n : 256;
		ok = getentropy(q, k) == 0;
	}
	if (!ok) {
		fputs("the system gives no random numbers\n", stderr);
		abort();
	}
}

/* ---- SHA-2 ---- */

#define ROT32(x, n) ((x) >> (n) | (x) << (32 - (n)))
#define ROT64(x, n) ((x) >> (n) | (x) << (64 - (n)))

/* The 8 values change their places in each round. Here the names do that, which is
 * a lot faster, and after 8 rounds they are back where they were. */
#define V(k)	v[(k - i) & 7]
#define CHOICE	((V(4) & V(5)) ^ (~V(4) & V(6)))
#define MOST_OF	((V(0) & V(1)) ^ (V(0) & V(2)) ^ (V(1) & V(2)))
#define EIGHT(ROUND) ROUND ROUND ROUND ROUND ROUND ROUND ROUND ROUND

static void
block_256(struct hash *h, const uint8_t *p)
{
	uint32_t w[64], v[8], a, b;
	int i;

	for (i = 0; i < 16; i++, p += 4)
		w[i] = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 |
		    (uint32_t)p[2] << 8 | p[3];
	for (; i < 64; i++) {
		a = w[i - 15];
		b = w[i - 2];
		w[i] = w[i - 16] + w[i - 7] + (ROT32(a, 7) ^ ROT32(a, 18) ^
		    a >> 3) + (ROT32(b, 17) ^ ROT32(b, 19) ^ b >> 10);
	}
	for (i = 0; i < 8; i++)
		v[i] = (uint32_t)h->h[i];
#define ROUND {								\
		a = V(7) + (ROT32(V(4), 6) ^ ROT32(V(4), 11) ^		\
		    ROT32(V(4), 25)) + CHOICE + (uint32_t)(		\
		    cube_roots[i] >> 32) + w[i];			\
		b = (ROT32(V(0), 2) ^ ROT32(V(0), 13) ^ ROT32(V(0),	\
		    22)) + MOST_OF;					\
		V(3) += a;						\
		V(7) = a + b;						\
		i++;							\
	}
	for (i = 0; i < 64;) {
		EIGHT(ROUND)
	}
#undef ROUND
	for (i = 0; i < 8; i++)
		h->h[i] = (uint32_t)(h->h[i] + v[i]);
}

static void
block_512(struct hash *h, const uint8_t *p)
{
	uint64_t w[80], v[8], a, b;
	int i, k;

	for (i = 0; i < 16; i++)
		for (w[i] = 0, k = 0; k < 8; k++)
			w[i] = w[i] << 8 | *p++;
	for (; i < 80; i++) {
		a = w[i - 15];
		b = w[i - 2];
		w[i] = w[i - 16] + w[i - 7] + (ROT64(a, 1) ^ ROT64(a, 8) ^
		    a >> 7) + (ROT64(b, 19) ^ ROT64(b, 61) ^ b >> 6);
	}
	memcpy(v, h->h, sizeof(v));
#define ROUND {								\
		a = V(7) + (ROT64(V(4), 14) ^ ROT64(V(4), 18) ^		\
		    ROT64(V(4), 41)) + CHOICE + cube_roots[i] + w[i];	\
		b = (ROT64(V(0), 28) ^ ROT64(V(0), 34) ^ ROT64(V(0),	\
		    39)) + MOST_OF;					\
		V(3) += a;						\
		V(7) = a + b;						\
		i++;							\
	}
	for (i = 0; i < 80;) {
		EIGHT(ROUND)
	}
#undef ROUND
	for (i = 0; i < 8; i++)
		h->h[i] += v[i];
}

/* ---- SHA-1 and MD5 ---- */

/* Two different texts with the same one of these can be made. They're only for
 * what was decided long ago, and where that doesn't matter. */
static void
block_160(struct hash *h, const uint8_t *p)
{
	uint32_t w[80], a = (uint32_t)h->h[0], b = (uint32_t)h->h[1],
	    c = (uint32_t)h->h[2], d = (uint32_t)h->h[3], e = (uint32_t)h->h[4], t;
	int i;

	for (i = 0; i < 16; i++, p += 4)
		w[i] = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 |
		    (uint32_t)p[2] << 8 | p[3];
	for (; i < 80; i++) {
		t = w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16];
		w[i] = ROT32(t, 31);
	}
	for (i = 0; i < 80; i++) {
		if (i < 20)
			t = ((b & c) | (~b & d)) + 0x5a827999;
		else if (i < 40)
			t = (b ^ c ^ d) + 0x6ed9eba1;
		else if (i < 60)
			t = ((b & c) | (b & d) | (c & d)) + 0x8f1bbcdc;
		else
			t = (b ^ c ^ d) + 0xca62c1d6;
		t += ROT32(a, 27) + e + w[i];
		e = d;
		d = c;
		c = ROT32(b, 2);
		b = a;
		a = t;
	}
	h->h[0] = (uint32_t)(h->h[0] + a);
	h->h[1] = (uint32_t)(h->h[1] + b);
	h->h[2] = (uint32_t)(h->h[2] + c);
	h->h[3] = (uint32_t)(h->h[3] + d);
	h->h[4] = (uint32_t)(h->h[4] + e);
}

/* 2^32 times |sin(1)|, |sin(2)| and so on */
static const uint32_t sines[64] = {
	0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a,
	0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be,
	0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821, 0xf61e2562, 0xc040b340,
	0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
	0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8,
	0x676f02d9, 0x8d2a4c8a, 0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c,
	0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa,
	0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
	0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92,
	0xffeff47d, 0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1,
	0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391
};

static void
block_128(struct hash *h, const uint8_t *p)
{
	static const uint8_t turns[4][4] = { { 7, 12, 17, 22 }, { 5, 9, 14, 20 },
	    { 4, 11, 16, 23 }, { 6, 10, 15, 21 } };
	uint32_t w[16], a = (uint32_t)h->h[0], b = (uint32_t)h->h[1],
	    c = (uint32_t)h->h[2], d = (uint32_t)h->h[3], t;
	int i, k;

	for (i = 0; i < 16; i++, p += 4)
		w[i] = (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 |
		    (uint32_t)p[1] << 8 | p[0];
	for (i = 0; i < 64; i++) {
		if (i < 16) {
			t = (b & c) | (~b & d);
			k = i;
		} else if (i < 32) {
			t = (b & d) | (c & ~d);
			k = (5 * i + 1) & 15;
		} else if (i < 48) {
			t = b ^ c ^ d;
			k = (3 * i + 5) & 15;
		} else {
			t = c ^ (b | ~d);
			k = 7 * i & 15;
		}
		t += a + w[k] + sines[i];
		a = d;
		d = c;
		c = b;
		b += ROT32(t, 32 - turns[i / 16][i & 3]);
	}
	h->h[0] = (uint32_t)(h->h[0] + a);
	h->h[1] = (uint32_t)(h->h[1] + b);
	h->h[2] = (uint32_t)(h->h[2] + c);
	h->h[3] = (uint32_t)(h->h[3] + d);
}

/* ---- All of them ---- */

static size_t
block_size(const struct hash *h)
{
	return h->size <= SHA256 ? 64 : 128;
}

static void
block(struct hash *h, const uint8_t *p)
{
	if (h->size == MD5)
		block_128(h, p);
	else if (h->size == SHA1)
		block_160(h, p);
	else if (h->size == SHA256)
		block_256(h, p);
	else
		block_512(h, p);
}

void
hash_start(struct hash *h, int size)
{
	static const uint64_t old[8] = { 0x67452301, 0xefcdab89, 0x98badcfe,
	    0x10325476, 0xc3d2e1f0 };
	int i;

	memset(h, 0, sizeof(*h));
	h->size = size;
	if (size < SHA256) {
		memcpy(h->h, old, sizeof(old));
		return;
	}
	for (i = 0; i < 8; i++)
		h->h[i] = size == SHA256 ? square_roots[i] >> 32 :
		    square_roots[size == SHA384 ? 8 + i : i];
}

void
hash_add(struct hash *h, const void *from, size_t n)
{
	const uint8_t *p = from;
	size_t size = block_size(h), at = h->n % size, k;

	h->n += n;
	if (at > 0 && n > 0) {
		k = size - at < n ? size - at : n;
		memcpy(h->part + at, p, k);
		p += k;
		n -= k;
		if (at + k < size)
			return;
		block(h, h->part);
	}
	for (; n >= size; p += size, n -= size)
		block(h, p);
	if (n > 0)
		memcpy(h->part, p, n);
}

void
hash_end(struct hash *h, uint8_t *out)
{
	uint64_t bits = h->n * 8;
	size_t size = block_size(h), at = h->n % size;
	int i, word = h->size <= SHA256 ? 4 : 8;

	h->part[at++] = 0x80;
	if (at > size - 2 * (size_t)word) {
		memset(h->part + at, 0, size - at);
		block(h, h->part);
		at = 0;
	}
	memset(h->part + at, 0, size - at);
	for (i = 0; i < 8; i++)
		h->part[h->size == MD5 ? size - 8 + (size_t)i : size - 1 -
		    (size_t)i] = (uint8_t)(bits >> 8 * i);
	block(h, h->part);
	for (i = 0; i < h->size; i++)
		out[i] = (uint8_t)(h->h[i / word] >> 8 * (h->size == MD5 ?
		    i % word : word - 1 - i % word));
	wipe(h, sizeof(*h));
}

void
hash_of(int size, const void *p, size_t n, uint8_t *out)
{
	struct hash h;

	hash_start(&h, size);
	hash_add(&h, p, n);
	hash_end(&h, out);
}

/* ---- HMAC and HKDF ---- */

void
hmac_start(struct hmac *h, int size, const void *key, size_t n)
{
	uint8_t pad[128] = { 0 };
	size_t i, all;

	hash_start(&h->in, size);
	hash_start(&h->out, size);
	all = block_size(&h->in);
	if (n > all)
		hash_of(size, key, n, pad);
	else if (n > 0)
		memcpy(pad, key, n);
	for (i = 0; i < all; i++)
		pad[i] ^= 0x36;
	hash_add(&h->in, pad, all);
	for (i = 0; i < all; i++)
		pad[i] ^= 0x36 ^ 0x5c;
	hash_add(&h->out, pad, all);
	wipe(pad, sizeof(pad));
}

void
hmac_add(struct hmac *h, const void *p, size_t n)
{
	hash_add(&h->in, p, n);
}

void
hmac_end(struct hmac *h, uint8_t *out)
{
	uint8_t in[HASH_MOST];
	size_t n = (size_t)h->in.size;

	hash_end(&h->in, in);
	hash_add(&h->out, in, n);
	hash_end(&h->out, out);
	wipe(in, sizeof(in));
}

void
hkdf_extract(int size, const void *salt, size_t salt_n, const void *key,
    size_t key_n, uint8_t *out)
{
	struct hmac h;

	hmac_start(&h, size, salt, salt_n);
	hmac_add(&h, key, key_n);
	hmac_end(&h, out);
}

void
hkdf_expand(int size, const uint8_t *key, const void *info, size_t info_n,
    uint8_t *out, size_t n)
{
	uint8_t t[HASH_MOST], i;
	struct hmac h;
	size_t k;

	for (i = 1; n > 0; i++, out += k, n -= k) {
		hmac_start(&h, size, key, (size_t)size);
		if (i > 1)
			hmac_add(&h, t, (size_t)size);
		hmac_add(&h, info, info_n);
		hmac_add(&h, &i, 1);
		hmac_end(&h, t);
		k = n < (size_t)size ? n : (size_t)size;
		memcpy(out, t, k);
	}
	wipe(t, sizeof(t));
}

void
key_from_text(int size, const void *text, size_t text_n, const void *salt,
    size_t salt_n, uint32_t rounds, uint8_t *key, size_t n)
{
	struct hmac first, h;
	uint8_t u[HASH_MOST], sum[HASH_MOST], number[4];
	uint32_t block_nr, i;
	size_t all = (size_t)size, k;

	hmac_start(&first, size, text, text_n);
	for (block_nr = 1; n > 0; block_nr++) {
		for (k = 0; k < 4; k++)
			number[k] = (uint8_t)(block_nr >> (24 - 8 * k));
		h = first;
		hmac_add(&h, salt, salt_n);
		hmac_add(&h, number, 4);
		hmac_end(&h, u);
		memcpy(sum, u, all);
		for (i = 1; i < rounds; i++) {
			h = first;
			hmac_add(&h, u, all);
			hmac_end(&h, u);
			for (k = 0; k < all; k++)
				sum[k] ^= u[k];
		}
		k = n < all ? n : all;
		memcpy(key, sum, k);
		key += k;
		n -= k;
	}
	wipe(&first, sizeof(first));
	wipe(&h, sizeof(h));
	wipe(u, sizeof(u));
	wipe(sum, sizeof(sum));
}

void
key_from_word(const char *word, const uint8_t *salt, size_t salt_n, int rounds,
    uint8_t key[32])
{
	key_from_text(SHA256, word, strlen(word), salt, salt_n, (uint32_t)rounds,
	    key, 32);
}
