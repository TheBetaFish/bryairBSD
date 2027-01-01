/* SPDX-License-Identifier: 0BSD */
/* Numbers with thousands of bits. The methods are in the Handbook of Applied
 * Cryptography, chapter 14, and the test for primes in FIPS 186-5, B.3. */
#include <string.h>

#include "big.h"
#include "crypto.h"

typedef unsigned __int128 wide;

/* All bits set if yes. The compiler mustn't see through it. */
static uint64_t
mask(bool yes)
{
	uint64_t m = -(uint64_t)yes;

	__asm__("" : "+r"(m));
	return m;
}

bool
big_read(uint64_t *to, int n, const uint8_t *p, size_t size)
{
	uint8_t more = 0;
	size_t i, at;

	memset(to, 0, (size_t)n * 8);
	for (i = 0; i < size; i++) {
		at = size - 1 - i;
		if (at / 8 < (size_t)n)
			to[at / 8] |= (uint64_t)p[i] << (at % 8 * 8);
		else
			more |= p[i];
	}
	return !more;
}

bool
big_write(const uint64_t *a, int n, uint8_t *p, size_t size)
{
	uint64_t more = 0;
	size_t i, at;

	for (i = 0; i < size; i++) {
		at = size - 1 - i;
		p[i] = at / 8 < (size_t)n ? (uint8_t)(a[at / 8] >> (at % 8 * 8)) : 0;
	}
	for (at = size; at < (size_t)n * 8; at++)
		more |= a[at / 8] >> (at % 8 * 8) & 0xff;
	return !more;
}

uint64_t
big_add(uint64_t *r, const uint64_t *a, const uint64_t *b, int n)
{
	wide t = 0;
	int i;

	for (i = 0; i < n; i++) {
		t += (wide)a[i] + b[i];
		r[i] = (uint64_t)t;
		t >>= 64;
	}
	return (uint64_t)t;
}

uint64_t
big_sub(uint64_t *r, const uint64_t *a, const uint64_t *b, int n)
{
	uint64_t less = 0;
	wide t;
	int i;

	for (i = 0; i < n; i++) {
		t = (wide)a[i] - b[i] - less;
		r[i] = (uint64_t)t;
		less = (uint64_t)(t >> 64) & 1;
	}
	return less;
}

void
big_mul(uint64_t *r, const uint64_t *a, const uint64_t *b, int n)
{
	wide t;
	int i, j;

	memset(r, 0, (size_t)n * 16);
	for (i = 0; i < n; i++) {
		for (t = 0, j = 0; j < n; j++) {
			t += (wide)a[i] * b[j] + r[i + j];
			r[i + j] = (uint64_t)t;
			t >>= 64;
		}
		r[i + n] = (uint64_t)t;
	}
}

void
big_pick(uint64_t *r, bool yes, const uint64_t *a, const uint64_t *b, int n)
{
	uint64_t m = mask(yes);
	int i;

	for (i = 0; i < n; i++)
		r[i] = (a[i] & m) | (b[i] & ~m);
}

bool
big_is_zero(const uint64_t *a, int n)
{
	uint64_t all = 0;

	while (n--)
		all |= a[n];
	return !all;
}

bool
big_less(const uint64_t *a, const uint64_t *b, int n)
{
	uint64_t less = 0;
	int i;

	for (i = 0; i < n; i++)
		less = (uint64_t)(((wide)a[i] - b[i] - less) >> 64) & 1;
	return less;
}

bool
big_same(const uint64_t *a, const uint64_t *b, int n)
{
	uint64_t other = 0;

	while (n--)
		other |= a[n] ^ b[n];
	return !other;
}

int
big_bits(const uint64_t *a, int n)
{
	while (n && !a[n - 1])
		n--;
	return n ? n * 64 - __builtin_clzll(a[n - 1]) : 0;
}

uint64_t
big_small_rest(const uint64_t *a, int n, uint64_t by)
{
	wide t = 0;

	while (n--)
		t = (t << 64 | a[n]) % by;
	return (uint64_t)t;
}

uint32_t
big_small_divide(uint64_t *a, int n, uint32_t by)
{
	uint64_t t = 0, high;

	while (n--) {
		t = t << 32 | a[n] >> 32;
		high = t / by;
		t = (t % by) << 32 | (uint32_t)a[n];
		a[n] = high << 32 | t / by;
		t %= by;
	}
	return (uint32_t)t;
}

/* Bit by bit: slow, but the same steps for every a. */
void
big_rest(uint64_t *r, const uint64_t *a, int a_n, const uint64_t *m, int m_n)
{
	uint64_t t[BIG_MOST], less[BIG_MOST], out;
	int i, j;

	memset(t, 0, sizeof(t));
	for (i = a_n * 64 - 1; i >= 0; i--) {
		out = t[m_n - 1] >> 63;
		for (j = m_n - 1; j > 0; j--)
			t[j] = t[j] << 1 | t[j - 1] >> 63;
		t[0] = t[0] << 1 | (a[i / 64] >> (i % 64) & 1);
		big_pick(t, big_sub(less, t, m, m_n) <= out, less, t, m_n);
	}
	memcpy(r, t, (size_t)m_n * 8);
	wipe(t, sizeof(t));
	wipe(less, sizeof(less));
}

/* ---- Modulo a number ---- */

/* r = a - m if high or a >= m */
static void
once_less(const struct modulus *m, uint64_t *r, const uint64_t *a, uint64_t high)
{
	uint64_t t[BIG_MOST];

	big_pick(r, big_sub(t, a, m->m, m->n) <= high, t, a, m->n);
}

void
mod_mul(const struct modulus *m, uint64_t *r, const uint64_t *a, const uint64_t *b)
{
	uint64_t t[BIG_MOST + 2], by;
	wide c, d;
	int i, j, n = m->n;

	memset(t, 0, ((size_t)n + 2) * 8);
	for (i = 0; i < n; i++) {
		c = (wide)a[i] * b[0] + t[0];
		by = (uint64_t)c * m->k;
		d = (wide)by * m->m[0] + (uint64_t)c;
		c >>= 64;
		d >>= 64;
		for (j = 1; j < n; j++) {
			c += (wide)a[i] * b[j] + t[j];
			d += (wide)by * m->m[j] + (uint64_t)c;
			c >>= 64;
			t[j - 1] = (uint64_t)d;
			d >>= 64;
		}
		c += d;
		c += t[n];
		t[n - 1] = (uint64_t)c;
		t[n] = (uint64_t)(c >> 64);
	}
	once_less(m, r, t, t[n]);
}

void
mod_add(const struct modulus *m, uint64_t *r, const uint64_t *a, const uint64_t *b)
{
	uint64_t high = big_add(r, a, b, m->n);

	once_less(m, r, r, high);
}

void
mod_sub(const struct modulus *m, uint64_t *r, const uint64_t *a, const uint64_t *b)
{
	uint64_t t[BIG_MOST], yes = mask(big_sub(r, a, b, m->n));
	int i;

	for (i = 0; i < m->n; i++)
		t[i] = m->m[i] & yes;
	big_add(r, r, t, m->n);
}

bool
mod_start(struct modulus *m, const uint64_t *number, int n)
{
	uint64_t x;
	int i;

	while (n && !number[n - 1])
		n--;
	if (!n || n > BIG_MOST || !(number[0] & 1) || (n == 1 && number[0] == 1))
		return false;
	memset(m, 0, sizeof(*m));
	m->n = n;
	memcpy(m->m, number, (size_t)n * 8);
	/* Each round doubles the bits of 1/m that are right. */
	for (x = 1, i = 0; i < 6; i++)
		x *= 2 - number[0] * x;
	m->k = -x;
	/* 2^(64 * n) by doubling, and from there on twice as many */
	m->one[0] = 1;
	for (i = 0; i < n * 64; i++)
		mod_add(m, m->one, m->one, m->one);
	memcpy(m->rr, m->one, sizeof(m->rr));
	for (i = 0; i < n * 64; i++)
		mod_add(m, m->rr, m->rr, m->rr);
	return true;
}

void
mod_in(const struct modulus *m, uint64_t *r, const uint64_t *a)
{
	mod_mul(m, r, a, m->rr);
}

void
mod_out(const struct modulus *m, uint64_t *r, const uint64_t *a)
{
	uint64_t one[BIG_MOST] = { 1 };

	mod_mul(m, r, a, one);
}

/* Four bits at a time. All of the table is read each time, as what's in the
 * processor's cache could tell which one was needed. */
void
mod_power(const struct modulus *m, uint64_t *r, const uint64_t *a,
    const uint64_t *e, int e_n)
{
	uint64_t table[16][BIG_MOST], t[BIG_MOST], yes;
	int i, j, k, n = m->n;
	unsigned four;

	memcpy(table[0], m->one, (size_t)n * 8);
	memcpy(table[1], a, (size_t)n * 8);
	for (i = 2; i < 16; i++)
		mod_mul(m, table[i], table[i - 1], a);
	memcpy(r, m->one, (size_t)n * 8);
	for (i = e_n * 16 - 1; i >= 0; i--) {
		for (j = 0; j < 4; j++)
			mod_mul(m, r, r, r);
		four = e[i / 16] >> (i % 16 * 4) & 15;
		memset(t, 0, (size_t)n * 8);
		for (j = 0; j < 16; j++) {
			yes = mask(((four ^ (unsigned)j) - 1) >> 31);
			for (k = 0; k < n; k++)
				t[k] |= table[j][k] & yes;
		}
		mod_mul(m, r, r, t);
	}
	wipe(table, sizeof(table));
	wipe(t, sizeof(t));
}

bool
mod_power_bytes(const uint8_t *m, size_t size, const uint8_t *a, size_t a_n,
    const uint8_t *e, size_t e_n, uint8_t *out)
{
	struct modulus mod;
	uint64_t x[BIG_MOST], y[BIG_MOST], z[BIG_MOST];
	int n = (int)((size + 7) / 8), many = (int)((e_n + 7) / 8);
	bool fine;

	if (!size || size > BIG_MOST * 8 || e_n > BIG_MOST * 8 || a_n > BIG_MOST * 8 ||
	    !big_read(x, n, m, size) || !mod_start(&mod, x, n))
		return false;
	fine = big_read(x, BIG_MOST, a, a_n) && big_read(y, many, e, e_n);
	big_rest(x, x, (int)((a_n + 7) / 8), mod.m, mod.n);
	mod_in(&mod, x, x);
	mod_power(&mod, z, x, y, many);
	mod_out(&mod, z, z);
	fine &= big_write(z, mod.n, out, size);
	wipe(x, sizeof(x));
	wipe(y, sizeof(y));
	wipe(z, sizeof(z));
	return fine;
}

/* ---- Primes ---- */

static void
random_below(uint64_t *r, const uint64_t *most, int n)
{
	int bits = big_bits(most, n), last = (bits + 63) / 64;

	do {
		memset(r, 0, (size_t)n * 8);
		random_bytes(r, (size_t)last * 8);
		if (bits % 64)
			r[last - 1] &= ~0ull >> (64 - bits % 64);
	} while (!big_less(r, most, n));
}

/* Miller and Rabin's test, with bases by chance */
static bool
passes(const uint64_t *a, int n, int times)
{
	struct modulus m;
	uint64_t less[BIG_MOST], odd[BIG_MOST], x[BIG_MOST], minus[BIG_MOST],
	    three[BIG_MOST] = { 3 }, two[BIG_MOST] = { 2 };
	int i, j, zeros = 0;
	bool good = true;

	if (!mod_start(&m, a, n))
		return false;
	n = m.n;
	memcpy(less, m.m, (size_t)n * 8);
	less[0]--;
	memcpy(odd, less, (size_t)n * 8);
	while (!(odd[0] & 1)) {
		for (i = 0; i < n; i++)
			odd[i] = odd[i] >> 1 | (i + 1 < n ? odd[i + 1] << 63 : 0);
		zeros++;
	}
	mod_in(&m, minus, less);
	big_sub(less, less, three, n);		/* so that x is 2 ... a - 2 */
	while (good && times--) {
		random_below(x, less, n);
		big_add(x, x, two, n);
		mod_in(&m, x, x);
		mod_power(&m, x, x, odd, n);
		if (big_same(x, m.one, n) || big_same(x, minus, n))
			continue;
		good = false;
		for (j = 1; j < zeros && !good; j++) {
			mod_mul(&m, x, x, x);
			good = big_same(x, minus, n);
		}
	}
	wipe(&m, sizeof(m));
	wipe(odd, sizeof(odd));
	wipe(less, sizeof(less));
	wipe(minus, sizeof(minus));
	wipe(x, sizeof(x));
	return good;
}

enum { SMALL_MOST = 8192, SMALL_MANY = 1028 };

static const uint16_t *
small_primes(void)
{
	static uint16_t all[SMALL_MANY];
	int i, j, n = 0;

	for (i = 2; !all[SMALL_MANY - 1] && i < SMALL_MOST; i++) {
		for (j = 0; j < n && i % all[j]; j++)
			;
		if (j == n)
			all[n++] = (uint16_t)i;
	}
	return all;
}

bool
big_is_prime(const uint64_t *a, int n)
{
	const uint16_t *small = small_primes();
	int i;

	for (i = 0; i < SMALL_MANY; i++)
		if (!big_small_rest(a, n, small[i]))
			return big_bits(a, n) < 14 && a[0] == small[i];
	return big_bits(a, n) > 1 && passes(a, n, 40);
}

/* Goes up from a random number to the next prime. The rests of dividing by small
 * ones are only calculated once. */
void
big_prime(uint64_t *p, int bits)
{
	const uint16_t *small = small_primes();
	uint64_t rest[SMALL_MANY], add[BIG_MOST], try[BIG_MOST];
	uint32_t up;
	int i, n = bits / 64;

	memset(add, 0, sizeof(add));
	for (;;) {
		random_bytes(p, (size_t)n * 8);
		p[n - 1] |= 3ull << 62;
		p[0] |= 1;
		for (i = 0; i < SMALL_MANY; i++)
			rest[i] = big_small_rest(p, n, small[i]);
		for (up = 0; up < (uint32_t)bits * 64; up += 2) {
			for (i = 1; i < SMALL_MANY && (rest[i] + up) % small[i]; i++)
				;
			if (i < SMALL_MANY)
				continue;
			add[0] = up;
			if (big_add(try, p, add, n))
				break;
			if (!passes(try, n, 1) || !passes(try, n, 40))
				continue;
			memcpy(p, try, (size_t)n * 8);
			wipe(try, sizeof(try));
			wipe(rest, sizeof(rest));
			return;
		}
	}
}
