/* SPDX-License-Identifier: 0BSD */
/* AES from FIPS 197, GCM from NIST SP 800-38D, ChaCha20 and Poly1305 from
 * RFC 8439. AES has no tables here: how long it takes to look something up in
 * one can give the key away. */
#include "crypto.h"

#include <string.h>

#if defined(__x86_64__) && !defined(PLAIN_AES)
#include <cpuid.h>
#include <immintrin.h>
#define FAST __attribute__((target("aes,pclmul,ssse3")))
#endif

static uint32_t
get32(const uint8_t *p)
{
	return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] <<
	    8 | p[0];
}

static uint64_t
get64(const uint8_t *p)
{
	return (uint64_t)get32(p + 4) << 32 | get32(p);
}

static void
put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
	p[2] = (uint8_t)(v >> 16);
	p[3] = (uint8_t)(v >> 24);
}

static void
put64(uint8_t *p, uint64_t v)
{
	put32(p, (uint32_t)v);
	put32(p + 4, (uint32_t)(v >> 32));
}

static uint64_t
big64(const uint8_t *p)
{
	uint64_t v = 0;
	int i;

	for (i = 0; i < 8; i++)
		v = v << 8 | p[i];
	return v;
}

static void
put_big64(uint8_t *p, uint64_t v)
{
	int i;

	for (i = 7; i >= 0; i--, v >>= 8)
		p[i] = (uint8_t)v;
}

/* ---- AES, 64 bytes at once ---- */

/* The bytes are taken apart: b[3] has the bits worth 8 of all 64. */
struct bits {
	uint64_t b[8];
};

/* Turn 8 by 8 bits around. */
static uint64_t
turn(uint64_t x)
{
	uint64_t t;

	t = (x ^ x >> 7) & 0x00aa00aa00aa00aa;
	x ^= t ^ t << 7;
	t = (x ^ x >> 14) & 0x0000cccc0000cccc;
	x ^= t ^ t << 14;
	t = (x ^ x >> 28) & 0x00000000f0f0f0f0;
	return x ^ t ^ t << 28;
}

static void
apart(struct bits *s, const uint8_t *p)
{
	int i, k;

	memset(s, 0, sizeof(*s));
	for (i = 0; i < 8; i++) {
		uint64_t v = turn(get64(p + 8 * i));

		for (k = 0; k < 8; k++)
			s->b[k] |= (v >> 8 * k & 255) << 8 * i;
	}
}

static void
together(const struct bits *s, uint8_t *p)
{
	int i, k;

	for (i = 0; i < 8; i++) {
		uint64_t v = 0;

		for (k = 0; k < 8; k++)
			v |= (s->b[k] >> 8 * i & 255) << 8 * k;
		put64(p + 8 * i, turn(v));
	}
}

/* 15 coefficients back to 8: x^8 is x^4 + x^3 + x + 1. */
static void
reduce(uint64_t *t, struct bits *r)
{
	int i;

	for (i = 14; i >= 8; i--) {
		t[i - 4] ^= t[i];
		t[i - 5] ^= t[i];
		t[i - 7] ^= t[i];
		t[i - 8] ^= t[i];
	}
	memcpy(r->b, t, sizeof(r->b));
}

static void
multiply(struct bits *r, const struct bits *a, const struct bits *b)
{
	uint64_t t[15] = { 0 };
	int i, k;

	for (i = 0; i < 8; i++)
		for (k = 0; k < 8; k++)
			t[i + k] ^= a->b[i] & b->b[k];
	reduce(t, r);
}

static void
square(struct bits *r, const struct bits *a, int times)
{
	*r = *a;
	while (times-- > 0) {
		uint64_t t[15] = { 0 };
		int i;

		for (i = 0; i < 8; i++)
			t[2 * i] = r->b[i];
		reduce(t, r);
	}
}

/* The S-box is 1/x, which is x^254, and then some mixing of bits. */
static void
substitute(struct bits *s)
{
	struct bits x2, x3, x12, x15, t;
	int i;

	square(&x2, s, 1);
	multiply(&x3, &x2, s);
	square(&x12, &x3, 2);
	multiply(&x15, &x12, &x3);
	square(&t, &x15, 4);		/* 240 */
	multiply(&t, &t, &x12);		/* 252 */
	multiply(&t, &t, &x2);		/* 254 */
	for (i = 0; i < 8; i++)
		s->b[i] = t.b[i] ^ t.b[(i + 4) & 7] ^ t.b[(i + 5) & 7] ^
		    t.b[(i + 6) & 7] ^ t.b[(i + 7) & 7] ^ (0x63 >> i & 1 ?
		    ~(uint64_t)0 : 0);
}

/* A block is 16 bits of each, and a column is 4 of them. */
static uint64_t
shift_rows(uint64_t x)
{
	const uint64_t row = 0x1111111111111111, all = 0x0001000100010001;
	uint64_t r = x & row, y;

	y = x & row << 1;
	r |= (y >> 4 & all * 0x0fff) | (y << 12 & all * 0xf000);
	y = x & row << 2;
	r |= (y >> 8 & all * 0x00ff) | (y << 8 & all * 0xff00);
	y = x & row << 3;
	return r | (y >> 12 & all * 0x000f) | (y << 4 & all * 0xfff0);
}

/* The byte that's n further down in the column */
static uint64_t
below(uint64_t x, int n)
{
	const uint64_t column = 0x1111111111111111;
	uint64_t low = column * ((1u << (4 - n)) - 1);

	return (x >> n & low) | (x << (4 - n) & ~low);
}

static void
mix_columns(struct bits *s)
{
	uint64_t a[8];
	int i;

	/* 2a + 3b + c + d is 2(a + b) + b + c + d. */
	for (i = 0; i < 8; i++)
		a[i] = s->b[i] ^ below(s->b[i], 1);
	for (i = 0; i < 8; i++) {
		uint64_t twice = i > 0 ? a[i - 1] : 0;

		if (i == 0 || i == 1 || i == 3 || i == 4)
			twice ^= a[7];
		s->b[i] = twice ^ below(s->b[i], 1) ^ below(a[i], 2);
	}
}

static void
aes_4_blocks(const struct aes *a, const uint8_t *in, uint8_t *out)
{
	struct bits s, keys[15];
	uint8_t four[64];
	int i, k;

	for (i = 0; i <= a->rounds; i++) {
		for (k = 0; k < 4; k++)
			memcpy(four + 16 * k, a->key[i], 16);
		apart(&keys[i], four);
	}
	apart(&s, in);
	for (k = 0; k < 8; k++)
		s.b[k] ^= keys[0].b[k];
	for (i = 1; i <= a->rounds; i++) {
		substitute(&s);
		for (k = 0; k < 8; k++)
			s.b[k] = shift_rows(s.b[k]);
		if (i < a->rounds)
			mix_columns(&s);
		for (k = 0; k < 8; k++)
			s.b[k] ^= keys[i].b[k];
	}
	together(&s, out);
	wipe(keys, sizeof(keys));
	wipe(four, sizeof(four));
}

static void
aes_keys(struct aes *a, const uint8_t *key, int words)
{
	uint8_t w[60][4], four[64] = { 0 }, power = 1;
	struct bits s;
	int i, k;

	a->rounds = words + 6;
	memcpy(w, key, 4 * (size_t)words);
	for (i = words; i < 4 * (a->rounds + 1); i++) {
		uint8_t t[4];

		memcpy(t, w[i - 1], 4);
		if (i % words == 0 || (words == 8 && i % words == 4)) {
			memcpy(four, t, 4);
			apart(&s, four);
			substitute(&s);
			together(&s, four);
			for (k = 0; k < 4; k++)
				t[k] = four[i % words == 0 ? (k + 1) & 3 : k];
			if (i % words == 0) {
				t[0] ^= power;
				power = (uint8_t)(power << 1 ^ (power >> 7) *
				    0x1b);
			}
		}
		for (k = 0; k < 4; k++)
			w[i][k] = w[i - words][k] ^ t[k];
	}
	memcpy(a->key, w, 16 * (size_t)(a->rounds + 1));
	wipe(w, sizeof(w));
	wipe(four, sizeof(four));
	wipe(&s, sizeof(s));
}

/* ---- The way back ---- */

/* Which bits of 1/x are where is found by undoing the mixing of substitute(). */
static void
substitute_back(struct bits *s)
{
	struct bits x2, x3, x12, x15, t;
	int i;

	t = *s;
	for (i = 0; i < 8; i++)
		s->b[i] = t.b[(i + 2) & 7] ^ t.b[(i + 5) & 7] ^ t.b[(i + 7) & 7] ^
		    (0x05 >> i & 1 ? ~(uint64_t)0 : 0);
	square(&x2, s, 1);
	multiply(&x3, &x2, s);
	square(&x12, &x3, 2);
	multiply(&x15, &x12, &x3);
	square(&t, &x15, 4);
	multiply(&t, &t, &x12);
	multiply(s, &t, &x2);
}

static void
open_4_blocks(const struct aes *a, const uint8_t *in, uint8_t *out)
{
	struct bits s, key;
	uint8_t four[64];
	int i, k;

	apart(&s, in);
	for (i = a->rounds; i >= 0; i--) {
		for (k = 0; k < 4; k++)
			memcpy(four + 16 * k, a->key[i], 16);
		apart(&key, four);
		for (k = 0; k < 8; k++)
			s.b[k] ^= key.b[k];
		if (i == 0)
			break;
		/* Mixing columns four times changes nothing, and neither does
		 * shifting rows. */
		if (i < a->rounds)
			for (k = 0; k < 3; k++)
				mix_columns(&s);
		for (k = 0; k < 8; k++)
			s.b[k] = shift_rows(shift_rows(shift_rows(s.b[k])));
		substitute_back(&s);
	}
	together(&s, out);
	wipe(&key, sizeof(key));
	wipe(four, sizeof(four));
}

/* ---- GCM ---- */

/* y = (y + the block) * h, one bit after the other */
static void
gcm_block(const struct aead *a, uint64_t y[2], const uint8_t *p)
{
	uint64_t hi = y[0] ^ big64(p), lo = y[1] ^ big64(p + 8), zh = 0, zl =
	    0, vh = a->h[0], vl = a->h[1], m;
	int i;

	for (i = 0; i < 128; i++) {
		m = -((i < 64 ? hi >> (63 - i) : lo >> (127 - i)) & 1);
		zh ^= vh & m;
		zl ^= vl & m;
		m = -(vl & 1);
		vl = vl >> 1 | vh << 63;
		vh = vh >> 1 ^ (m & 0xe100000000000000);
	}
	y[0] = zh;
	y[1] = zl;
}

static void
gcm_add(const struct aead *a, uint64_t y[2], const uint8_t *p, size_t n)
{
	uint8_t last[16] = { 0 };

	for (; n >= 16; p += 16, n -= 16)
		gcm_block(a, y, p);
	if (n > 0) {
		memcpy(last, p, n);
		gcm_block(a, y, last);
	}
}

static void
count(uint8_t *block, uint32_t by)
{
	uint32_t v = (uint32_t)block[12] << 24 | (uint32_t)block[13] << 16 |
	    (uint32_t)block[14] << 8 | block[15];

	v += by;
	block[12] = (uint8_t)(v >> 24);
	block[13] = (uint8_t)(v >> 16);
	block[14] = (uint8_t)(v >> 8);
	block[15] = (uint8_t)v;
}

static void
aes_stream(const struct aead *a, const uint8_t nonce[12], uint32_t from,
    const uint8_t *in, size_t n, uint8_t *out)
{
	uint8_t blocks[64], key[64];
	size_t i, k;

	for (i = 0; i < 4; i++) {
		memcpy(blocks + 16 * i, nonce, 12);
		memset(blocks + 16 * i + 12, 0, 4);
		count(blocks + 16 * i, from + (uint32_t)i);
	}
	for (; n > 0; in += k, out += k, n -= k) {
		aes_4_blocks(&a->aes, blocks, key);
		k = n < 64 ? n : 64;
		for (i = 0; i < k; i++)
			out[i] = in[i] ^ key[i];
		for (i = 0; i < 4; i++)
			count(blocks + 16 * i, 4);
	}
	wipe(key, sizeof(key));
}

/* The same with the instructions that most processors have for it */
#ifdef FAST
bool
aes_is_fast(void)
{
	static _Atomic int known;	/* the same for all threads */
	unsigned a, b, c = 0, d;

	if (known == 0)
		known = __get_cpuid(1, &a, &b, &c, &d) && (c & bit_AES) != 0 &&
		    (c & bit_PCLMUL) != 0 && (c & bit_SSSE3) != 0 ? 1 : 2;
	return known == 1;
}

FAST static __m128i
backwards(__m128i x)
{
	return _mm_shuffle_epi8(x, _mm_set_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9,
	    10, 11, 12, 13, 14, 15));
}

/* A product of 256 bits is added up in three parts, */
FAST static void
part_products(__m128i a, __m128i b, __m128i *lo, __m128i *mid, __m128i *hi)
{
	*lo = _mm_xor_si128(*lo, _mm_clmulepi64_si128(a, b, 0x00));
	*hi = _mm_xor_si128(*hi, _mm_clmulepi64_si128(a, b, 0x11));
	*mid = _mm_xor_si128(*mid, _mm_xor_si128(_mm_clmulepi64_si128(a, b,
	    0x01), _mm_clmulepi64_si128(a, b, 0x10)));
}

/* and brought back to 128. The bits are in GCM's reversed order, which makes
 * the product one bit short: start() has h times x for that. */
FAST static __m128i
bring_back(__m128i lo, __m128i mid, __m128i hi)
{
	const __m128i poly = _mm_set_epi64x(0, (long long)0xc200000000000000);
	int i;

	lo = _mm_xor_si128(lo, _mm_slli_si128(mid, 8));
	hi = _mm_xor_si128(hi, _mm_srli_si128(mid, 8));
	for (i = 0; i < 2; i++)
		lo = _mm_xor_si128(_mm_shuffle_epi32(lo, 0x4e),
		    _mm_clmulepi64_si128(lo, poly, 0x00));
	return _mm_xor_si128(hi, lo);
}

FAST static void
fast_start(struct aead *a)
{
	uint64_t hi = a->h[0], lo = a->h[1], over = -(hi >> 63);
	__m128i h, p, l, m, u;
	int i;

	hi = hi << 1 | lo >> 63;
	lo = lo << 1;
	hi ^= over & 0xc200000000000000;
	lo ^= over & 1;
	h = p = _mm_set_epi64x((long long)hi, (long long)lo);
	for (i = 0; i < 4; i++) {
		_mm_storeu_si128((__m128i *)a->powers[i], p);
		l = m = u = _mm_setzero_si128();
		part_products(p, h, &l, &m, &u);
		p = bring_back(l, m, u);
	}
}

FAST static void
fast_add(const struct aead *a, uint64_t y64[2], const uint8_t *p, size_t n)
{
	__m128i y = _mm_set_epi64x((long long)y64[0], (long long)y64[1]), h[4],
	    lo, mid, hi;
	uint8_t last[16] = { 0 }, out[16];
	int i;

	for (i = 0; i < 4; i++)
		h[i] = _mm_loadu_si128((const __m128i *)a->powers[i]);
	while (n > 0) {
		int many = n >= 64 ? 4 : 1;

		if (n < 16) {
			memcpy(last, p, n);
			p = last;
			n = 16;
		}
		lo = mid = hi = _mm_setzero_si128();
		for (i = 0; i < many; i++, p += 16, n -= 16) {
			__m128i x = backwards(_mm_loadu_si128(
			    (const __m128i *)p));

			if (i == 0)
				x = _mm_xor_si128(x, y);
			part_products(x, h[many - 1 - i], &lo, &mid, &hi);
		}
		y = bring_back(lo, mid, hi);
	}
	_mm_storeu_si128((__m128i *)out, y);
	y64[0] = get64(out + 8);
	y64[1] = get64(out);
}

FAST static void
fast_stream(const struct aead *a, const uint8_t nonce[12], uint32_t from,
    const uint8_t *in, size_t n, uint8_t *out)
{
	const __m128i one = _mm_set_epi32(1, 0, 0, 0);
	__m128i keys[15], at, b[8];
	uint8_t first[16] = { 0 }, last[16];
	const __m128i turned = _mm_set_epi8(12, 13, 14, 15, 11, 10, 9, 8, 7, 6,
	    5, 4, 3, 2, 1, 0);
	size_t k;
	int i, r, many;

	for (i = 0; i <= a->aes.rounds; i++)
		keys[i] = _mm_loadu_si128((const __m128i *)a->aes.key[i]);
	memcpy(first, nonce, 12);
	put32(first + 12, from);
	at = _mm_loadu_si128((__m128i *)first);
	while (n > 0) {
		many = n >= 128 ? 8 : (int)((n + 15) / 16);
		for (i = 0; i < many; i++) {
			b[i] = _mm_xor_si128(_mm_shuffle_epi8(at, turned),
			    keys[0]);
			at = _mm_add_epi32(at, one);
		}
		for (r = 1; r < a->aes.rounds; r++)
			for (i = 0; i < many; i++)
				b[i] = _mm_aesenc_si128(b[i], keys[r]);
		for (i = 0; i < many; i++) {
			b[i] = _mm_aesenclast_si128(b[i], keys[r]);
			if (n >= 16) {
				_mm_storeu_si128((__m128i *)out,
				    _mm_xor_si128(b[i], _mm_loadu_si128(
				    (const __m128i *)in)));
				in += 16;
				out += 16;
				n -= 16;
			} else {
				_mm_storeu_si128((__m128i *)last, b[i]);
				for (k = 0; k < n; k++)
					out[k] = in[k] ^ last[k];
				n = 0;
			}
		}
	}
}

FAST static void
fast_back(struct aes *a)
{
	int i;

	memcpy(a->back[0], a->key[0], 16);
	memcpy(a->back[a->rounds], a->key[a->rounds], 16);
	for (i = 1; i < a->rounds; i++)
		_mm_storeu_si128((__m128i *)a->back[i], _mm_aesimc_si128(
		    _mm_loadu_si128((const __m128i *)a->key[i])));
}

FAST static void
fast_blocks(const struct aes *a, const uint8_t *in, size_t n, uint8_t *out, bool open)
{
	__m128i keys[15], b[8];
	int i, r, many;

	for (i = 0; i <= a->rounds; i++)
		keys[i] = _mm_loadu_si128((const __m128i *)(open ?
		    a->back[a->rounds - i] : a->key[i]));
	for (; n > 0; n -= (size_t)many, in += 16 * many, out += 16 * many) {
		many = n < 8 ? (int)n : 8;
		for (i = 0; i < many; i++)
			b[i] = _mm_xor_si128(_mm_loadu_si128((const __m128i *)(in +
			    16 * i)), keys[0]);
		for (r = 1; r < a->rounds; r++)
			for (i = 0; i < many; i++)
				b[i] = open ? _mm_aesdec_si128(b[i], keys[r]) :
				    _mm_aesenc_si128(b[i], keys[r]);
		for (i = 0; i < many; i++)
			_mm_storeu_si128((__m128i *)(out + 16 * i), open ?
			    _mm_aesdeclast_si128(b[i], keys[r]) :
			    _mm_aesenclast_si128(b[i], keys[r]));
	}
}
#else
bool
aes_is_fast(void)
{
	return false;
}
#endif

/* ---- AES on its own ---- */

void
aes_start(struct aes *a, const uint8_t *key, size_t size)
{
	memset(a, 0, sizeof(*a));
	aes_keys(a, key, (int)size / 4);
#ifdef FAST
	if (aes_is_fast())
		fast_back(a);
#endif
}

static void
blocks(const struct aes *a, const uint8_t *in, size_t n, uint8_t *out, bool open)
{
	uint8_t four[64];
	size_t k;

#ifdef FAST
	if (aes_is_fast()) {
		fast_blocks(a, in, n, out, open);
		return;
	}
#endif
	for (; n > 0; n -= k, in += 16 * k, out += 16 * k) {
		k = n < 4 ? n : 4;
		memset(four, 0, sizeof(four));
		memcpy(four, in, 16 * k);
		if (open)
			open_4_blocks(a, four, four);
		else
			aes_4_blocks(a, four, four);
		memcpy(out, four, 16 * k);
	}
	wipe(four, sizeof(four));
}

void
aes_seal(const struct aes *a, const uint8_t *in, size_t n, uint8_t *out)
{
	blocks(a, in, n, out, false);
}

void
aes_open(const struct aes *a, const uint8_t *in, size_t n, uint8_t *out)
{
	blocks(a, in, n, out, true);
}

void
aes_cbc_seal(const struct aes *a, uint8_t at[AES_BLOCK], const uint8_t *in, size_t n,
    uint8_t *out)
{
	int i;

	for (; n > 0; n--, in += AES_BLOCK, out += AES_BLOCK) {
		for (i = 0; i < AES_BLOCK; i++)
			at[i] ^= in[i];
		blocks(a, at, 1, at, false);
		memcpy(out, at, AES_BLOCK);
	}
}

void
aes_cbc_open(const struct aes *a, uint8_t at[AES_BLOCK], const uint8_t *in, size_t n,
    uint8_t *out)
{
	uint8_t was[8 * AES_BLOCK], now[8 * AES_BLOCK];
	size_t i, k;

	for (; n > 0; n -= k, in += k * AES_BLOCK, out += k * AES_BLOCK) {
		k = n < 8 ? n : 8;
		memcpy(was, in, k * AES_BLOCK);
		blocks(a, was, k, now, true);
		for (i = 0; i < AES_BLOCK; i++)
			now[i] ^= at[i];
		for (; i < k * AES_BLOCK; i++)
			now[i] ^= was[i - AES_BLOCK];
		memcpy(at, was + (k - 1) * AES_BLOCK, AES_BLOCK);
		memcpy(out, now, k * AES_BLOCK);
	}
	wipe(now, sizeof(now));
}

void
aes_count(const struct aes *a, uint8_t at[AES_BLOCK], const uint8_t *in, size_t n,
    uint8_t *out)
{
	uint64_t high = big64(at), low = big64(at + 8);
	uint8_t key[8 * AES_BLOCK];
	size_t i, k;

	for (; n > 0; n -= k, in += k, out += k) {
		k = n < sizeof(key) ? n : sizeof(key);
		for (i = 0; i < k; i += AES_BLOCK) {
			put_big64(key + i, high);
			put_big64(key + i + 8, low++);
			high += low == 0;
		}
		blocks(a, key, (k + 15) / 16, key, false);
		for (i = 0; i + 8 <= k; i += 8)
			put64(out + i, get64(in + i) ^ get64(key + i));
		for (; i < k; i++)
			out[i] = in[i] ^ key[i];
	}
	put_big64(at, high);
	put_big64(at + 8, low);
	wipe(key, sizeof(key));
}

static void
stream(const struct aead *a, const uint8_t nonce[12], uint32_t from,
    const uint8_t *in, size_t n, uint8_t *out)
{
#ifdef FAST
	if (aes_is_fast()) {
		fast_stream(a, nonce, from, in, n, out);
		return;
	}
#endif
	aes_stream(a, nonce, from, in, n, out);
}

static void
gcm_tag(const struct aead *a, const uint8_t nonce[12], const void *also,
    size_t also_n, const uint8_t *data, size_t n, uint8_t *tag)
{
	void (*add)(const struct aead *, uint64_t *, const uint8_t *, size_t) =
	    gcm_add;
	uint64_t y[2] = { 0, 0 };
	uint8_t sizes[16];

#ifdef FAST
	if (aes_is_fast())
		add = fast_add;
#endif
	add(a, y, also, also_n);
	add(a, y, data, n);
	put_big64(sizes, (uint64_t)also_n * 8);
	put_big64(sizes + 8, (uint64_t)n * 8);
	add(a, y, sizes, 16);
	put_big64(tag, y[0]);
	put_big64(tag + 8, y[1]);
	stream(a, nonce, 1, tag, 16, tag);
}

/* ---- ChaCha20 and Poly1305 ---- */

#define ROT(x, n) ((x) << (n) | (x) >> (32 - (n)))
#define QUARTER(a, b, c, d) \
	(a += b, d = ROT(d ^ a, 16), c += d, b = ROT(b ^ c, 12), \
	a += b, d = ROT(d ^ a, 8), c += d, b = ROT(b ^ c, 7))

static void
chacha_block(const uint8_t *key, const uint8_t nonce[12], uint32_t at,
    uint8_t *out)
{
	uint32_t s[16], x[16];
	int i;

	for (i = 0; i < 4; i++)
		s[i] = get32((const uint8_t *)"expand 32-byte k" + 4 * i);
	for (i = 0; i < 8; i++)
		s[4 + i] = get32(key + 4 * i);
	s[12] = at;
	for (i = 0; i < 3; i++)
		s[13 + i] = get32(nonce + 4 * i);
	memcpy(x, s, sizeof(x));
	for (i = 0; i < 10; i++) {
		QUARTER(x[0], x[4], x[8], x[12]);
		QUARTER(x[1], x[5], x[9], x[13]);
		QUARTER(x[2], x[6], x[10], x[14]);
		QUARTER(x[3], x[7], x[11], x[15]);
		QUARTER(x[0], x[5], x[10], x[15]);
		QUARTER(x[1], x[6], x[11], x[12]);
		QUARTER(x[2], x[7], x[8], x[13]);
		QUARTER(x[3], x[4], x[9], x[14]);
	}
	for (i = 0; i < 16; i++)
		put32(out + 4 * i, x[i] + s[i]);
}

static void
chacha_stream(const uint8_t *key, const uint8_t nonce[12], uint32_t at,
    const uint8_t *in, size_t n, uint8_t *out)
{
	uint8_t block[64];
	size_t i, k;

	for (; n > 0; in += k, out += k, n -= k) {
		chacha_block(key, nonce, at++, block);
		k = n < 64 ? n : 64;
		for (i = 0; i < k; i++)
			out[i] = in[i] ^ block[i];
	}
	wipe(block, sizeof(block));
}

/* A number of 130 bits in h, which is multiplied by r after each block. */
struct poly {
	uint64_t h[3], r[2];
};

static void
poly_add(struct poly *p, const uint8_t *in, size_t n)
{
	uint8_t last[16] = { 0 };
	unsigned __int128 a, b;
	uint64_t h0 = p->h[0], h1 = p->h[1], h2 = p->h[2], r0 = p->r[0], r1 =
	    p->r[1], five = r1 + (r1 >> 2), d;

	/* TLS fills up what's shorter than 16 with zeros. */
	while (n > 0) {
		if (n < 16) {
			memcpy(last, in, n);
			in = last;
			n = 16;
		}
		a = (unsigned __int128)h0 + get64(in);
		h0 = (uint64_t)a;
		a = (unsigned __int128)h1 + get64(in + 8) + (uint64_t)(a >>
		    64);
		h1 = (uint64_t)a;
		h2 += 1 + (uint64_t)(a >> 64);
		in += 16;
		n -= 16;
		/* r is made so that r1 can be divided by 4. */
		a = (unsigned __int128)h0 * r0 + (unsigned __int128)h1 * five;
		b = (unsigned __int128)h0 * r1 + (unsigned __int128)h1 * r0 +
		    (unsigned __int128)(h2 * five);
		d = h2 * r0;
		h0 = (uint64_t)a;
		b += (uint64_t)(a >> 64);
		h1 = (uint64_t)b;
		d += (uint64_t)(b >> 64);
		h2 = d & 3;
		/* 2^130 is 5 */
		a = (unsigned __int128)h0 + (d & ~(uint64_t)3) + (d >> 2);
		h0 = (uint64_t)a;
		a = (unsigned __int128)h1 + (uint64_t)(a >> 64);
		h1 = (uint64_t)a;
		h2 += (uint64_t)(a >> 64);
	}
	p->h[0] = h0;
	p->h[1] = h1;
	p->h[2] = h2;
}

static void
chacha_tag(const struct aead *k, const uint8_t nonce[12], const void *also,
    size_t also_n, const uint8_t *data, size_t n, uint8_t *tag)
{
	uint8_t key[64], sizes[16];
	unsigned __int128 a;
	struct poly p = { 0 };
	uint64_t h0, h1, h2, m;

	chacha_block(k->key, nonce, 0, key);
	p.r[0] = get64(key) & 0x0ffffffc0fffffff;
	p.r[1] = get64(key + 8) & 0x0ffffffc0ffffffc;
	poly_add(&p, also, also_n);
	poly_add(&p, data, n);
	put64(sizes, also_n);
	put64(sizes + 8, n);
	poly_add(&p, sizes, 16);
	/* If it's 2^130 - 5 or more, take that away. */
	a = (unsigned __int128)p.h[0] + 5;
	h0 = (uint64_t)a;
	a = (unsigned __int128)p.h[1] + (uint64_t)(a >> 64);
	h1 = (uint64_t)a;
	h2 = p.h[2] + (uint64_t)(a >> 64);
	m = -(h2 >> 2 & 1);
	h0 = (h0 & m) | (p.h[0] & ~m);
	h1 = (h1 & m) | (p.h[1] & ~m);
	a = (unsigned __int128)h0 + get64(key + 16);
	put64(tag, (uint64_t)a);
	put64(tag + 8, h1 + get64(key + 24) + (uint64_t)(a >> 64));
	wipe(key, sizeof(key));
	wipe(&p, sizeof(p));
}

/* ---- For all of them ---- */

void
aead_start(struct aead *a, enum cipher kind, const uint8_t *key)
{
	uint8_t zero[16] = { 0 };

	memset(a, 0, sizeof(*a));
	a->kind = kind;
	if (kind == CHACHA20_POLY1305) {
		memcpy(a->key, key, 32);
		return;
	}
	aes_start(&a->aes, key, kind == AES_128_GCM ? 16 : 32);
	{
		uint8_t four[64] = { 0 };

		aes_4_blocks(&a->aes, four, four);
		memcpy(zero, four, 16);
		wipe(four, sizeof(four));
	}
	a->h[0] = big64(zero);
	a->h[1] = big64(zero + 8);
	wipe(zero, sizeof(zero));
#ifdef FAST
	if (aes_is_fast())
		fast_start(a);
#endif
}

void
aead_seal_apart(const struct aead *a, const uint8_t nonce[12], const void *also,
    size_t also_n, const uint8_t *in, size_t n, uint8_t *out, uint8_t tag[TAG])
{
	if (a->kind == CHACHA20_POLY1305) {
		chacha_stream(a->key, nonce, 1, in, n, out);
		chacha_tag(a, nonce, also, also_n, out, n, tag);
	} else {
		stream(a, nonce, 2, in, n, out);
		gcm_tag(a, nonce, also, also_n, out, n, tag);
	}
}

bool
aead_open_apart(const struct aead *a, const uint8_t nonce[12], const void *also,
    size_t also_n, const uint8_t *in, size_t n, uint8_t *out, const uint8_t tag[TAG])
{
	uint8_t want[TAG];

	if (a->kind == CHACHA20_POLY1305)
		chacha_tag(a, nonce, also, also_n, in, n, want);
	else
		gcm_tag(a, nonce, also, also_n, in, n, want);
	if (!same_secret(want, tag, TAG))
		return false;
	if (a->kind == CHACHA20_POLY1305)
		chacha_stream(a->key, nonce, 1, in, n, out);
	else
		stream(a, nonce, 2, in, n, out);
	return true;
}

void
aead_seal(const struct aead *a, const uint8_t nonce[12], const void *also,
    size_t also_n, const uint8_t *in, size_t n, uint8_t *out)
{
	aead_seal_apart(a, nonce, also, also_n, in, n, out, out + n);
}

bool
aead_open(const struct aead *a, const uint8_t nonce[12], const void *also,
    size_t also_n, const uint8_t *in, size_t n, uint8_t *out)
{
	return n >= TAG && aead_open_apart(a, nonce, also, also_n, in, n - TAG, out,
	    in + n - TAG);
}
