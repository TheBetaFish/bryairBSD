/* SPDX-License-Identifier: 0BSD */
/* Ed25519 from RFC 8032, and its keys from RFC 8410. What's done with a secret
 * takes the same time whatever it is. */
#include "sign.h"

#include <stdio.h>
#include <string.h>

#include "crypto.h"

typedef unsigned __int128 wide;

/* ---- Numbers modulo 2^255 - 19 ---- */

/* 5 times 51 bits. What fe_mul makes has a little more than that at most, and all
 * it's given may have up to 54: so a sum or a difference of two products can go
 * back in, and a difference may take away the double of a product. */
typedef uint64_t fe[5];

#define LOW51 (((uint64_t)1 << 51) - 1)

static const fe fe_one = { 1 };

static void
fe_mul(fe r, const fe a, const fe b)
{
	wide t[5] = { 0 };
	int i, j;

	for (i = 0; i < 5; i++)
		for (j = 0; j < 5; j++)
			t[(i + j) % 5] += (wide)a[i] * (i + j < 5 ? b[j] :
			    b[j] * 19);
	for (i = 0; i < 4; i++) {
		t[i + 1] += t[i] >> 51;
		r[i] = (uint64_t)t[i] & LOW51;
	}
	r[4] = (uint64_t)t[4] & LOW51;
	t[0] = (t[4] >> 51) * 19 + r[0];
	r[0] = (uint64_t)t[0] & LOW51;
	r[1] += (uint64_t)(t[0] >> 51);
}

static void
fe_add(fe r, const fe a, const fe b)
{
	int i;

	for (i = 0; i < 5; i++)
		r[i] = a[i] + b[i];
}

/* 4 times the prime is added, so that nothing gets negative. */
static void
fe_sub(fe r, const fe a, const fe b)
{
	int i;

	for (i = 0; i < 5; i++)
		r[i] = a[i] + 4 * (LOW51 - (i == 0 ? 18 : 0)) - b[i];
}

static void
fe_to_bytes(const fe a, uint8_t *out)
{
	uint64_t t[5], over = 19;
	int i, k;

	memcpy(t, a, sizeof(t));
	for (k = 0; k < 2; k++) {
		for (i = 0; i < 4; i++) {
			t[i + 1] += t[i] >> 51;
			t[i] &= LOW51;
		}
		t[0] += 19 * (t[4] >> 51);
		t[4] &= LOW51;
	}
	/* Would it be more than 2^255 with 19 on top? */
	for (i = 0; i < 5; i++)
		over = (t[i] + over) >> 51;
	t[0] += 19 * over;
	for (i = 0; i < 5; i++) {
		if (i < 4)
			t[i + 1] += t[i] >> 51;
		t[i] &= LOW51;
	}
	memset(out, 0, 32);
	for (i = 0; i < 255; i++)
		out[i / 8] |= (uint8_t)((t[i / 51] >> i % 51 & 1) << i % 8);
}

static bool
fe_same(const fe a, const fe b)
{
	uint8_t one[32], other[32];

	fe_to_bytes(a, one);
	fe_to_bytes(b, other);
	return same_secret(one, other, 32);
}

/* a to the power of 2^bits - 1 - less. All that's needed here looks like that. */
static void
fe_power(fe r, const fe a, int bits, unsigned less)
{
	fe v = { 1 };
	int i;

	for (i = bits - 1; i >= 0; i--) {
		fe_mul(v, v, v);
		if (i > 7 || (less >> i & 1) == 0)
			fe_mul(v, v, a);
	}
	memcpy(r, v, sizeof(v));
}

static void
fe_invert(fe r, const fe a)
{
	fe_power(r, a, 255, 20);	/* the prime - 2 */
}

/* ---- Points of the curve -x^2 + y^2 = 1 + d x^2 y^2 ---- */

/* x / z and y / z, and t is x y / z */
struct point {
	fe x, y, z, t;
};

static const struct point nowhere = { { 0 }, { 1 }, { 1 }, { 0 } };

/* d is -121665 / 121666 */
static void
curve_d(fe d)
{
	static const fe top = { 121665 }, below = { 121666 }, none = { 0 };
	fe a, b;

	fe_invert(a, below);
	fe_sub(b, none, top);
	fe_mul(d, a, b);
}

/* The sum of any two, also of the same: no case is special. */
static void
point_add(struct point *r, const struct point *p, const struct point *q,
    const fe d)
{
	fe a, b, c, e, f, g, h, s, t;

	fe_sub(s, p->y, p->x);
	fe_sub(t, q->y, q->x);
	fe_mul(a, s, t);
	fe_add(s, p->y, p->x);
	fe_add(t, q->y, q->x);
	fe_mul(b, s, t);
	fe_mul(c, p->t, q->t);
	fe_mul(c, c, d);
	fe_add(c, c, c);
	fe_mul(s, p->z, q->z);
	fe_add(s, s, s);
	fe_sub(e, b, a);
	fe_sub(f, s, c);
	fe_add(g, s, c);
	fe_add(h, b, a);
	fe_mul(r->x, e, f);
	fe_mul(r->y, g, h);
	fe_mul(r->t, e, h);
	fe_mul(r->z, f, g);
}

/* p times k, which has 32 bytes */
static void
point_mul(struct point *r, const struct point *p, const uint8_t *k, const fe d)
{
	struct point sum = nowhere, more;
	int i, j;

	for (i = 255; i >= 0; i--) {
		uint64_t m = -(uint64_t)(k[i / 8] >> i % 8 & 1);

		point_add(&sum, &sum, &sum, d);
		point_add(&more, &sum, p, d);
		for (j = 0; j < 5; j++) {
			sum.x[j] ^= (sum.x[j] ^ more.x[j]) & m;
			sum.y[j] ^= (sum.y[j] ^ more.y[j]) & m;
			sum.z[j] ^= (sum.z[j] ^ more.z[j]) & m;
			sum.t[j] ^= (sum.t[j] ^ more.t[j]) & m;
		}
	}
	*r = sum;
	wipe(&sum, sizeof(sum));
	wipe(&more, sizeof(more));
}

/* y, and in the highest bit whether x is odd */
static void
point_write(const struct point *p, uint8_t *out)
{
	fe z, x, y;
	uint8_t odd[32];

	fe_invert(z, p->z);
	fe_mul(x, p->x, z);
	fe_mul(y, p->y, z);
	fe_to_bytes(x, odd);
	fe_to_bytes(y, out);
	out[31] |= (uint8_t)(odd[0] << 7);
	wipe(z, sizeof(z));
}

/* False if there's no such point, or if that isn't the one way to write it. */
static bool
point_read(struct point *p, const uint8_t *in, const fe d)
{
	static const fe none = { 0 }, two = { 2 };
	uint8_t back[32];
	fe u, v, w, x;
	int i;

	memset(p, 0, sizeof(*p));
	for (i = 0; i < 255; i++)
		p->y[i / 51] |= (uint64_t)(in[i / 8] >> i % 8 & 1) << i % 51;
	fe_to_bytes(p->y, back);
	back[31] |= in[31] & 128;
	if (memcmp(back, in, 32) != 0)
		return false;
	/* x^2 = u / v, with u = y^2 - 1 and v = d y^2 + 1 */
	fe_mul(w, p->y, p->y);
	fe_sub(u, w, fe_one);
	fe_mul(v, w, d);
	fe_add(v, v, fe_one);
	/* x = u v^3 (u v^7)^((the prime - 5) / 8) */
	fe_mul(w, v, v);
	fe_mul(w, w, v);
	fe_mul(x, w, u);
	fe_mul(w, w, w);
	fe_mul(w, w, v);
	fe_mul(w, w, u);
	fe_power(w, w, 252, 2);
	fe_mul(x, x, w);
	/* That can be off by the root of -1. */
	fe_mul(w, x, x);
	fe_mul(w, w, v);
	if (!fe_same(w, u)) {
		fe_add(w, w, u);
		if (!fe_same(w, none))
			return false;
		fe_power(w, two, 253, 4);
		fe_mul(x, x, w);
	}
	fe_to_bytes(x, back);
	if ((back[0] & 1) != in[31] >> 7) {
		if (fe_same(x, none))
			return false;
		fe_sub(x, none, x);
	}
	fe_mul(p->x, x, fe_one);
	memcpy(p->z, fe_one, sizeof(fe));
	fe_mul(p->t, p->x, p->y);
	return true;
}

/* The point that all keys are multiples of: y is 4 / 5, and x is even. */
static void
point_base(struct point *p, const fe d)
{
	uint8_t in[32];

	memset(in, 0x66, sizeof(in));
	in[0] = 0x58;
	point_read(p, in, d);
}

/* ---- Numbers modulo the count of those multiples ---- */

/* 2^252 + 27742317777372353535851937790883648493 */
static const uint64_t count[4] = { 0x5812631a5cf5d3ed, 0x14def9dea2f79cd6, 0,
    0x1000000000000000 };

/* a = a + b. Both are less than the count, as is the result. */
static void
number_add(uint64_t *a, const uint64_t *b)
{
	uint64_t t[4], over = 0, less = 0;
	int i;

	for (i = 0; i < 4; i++) {
		wide s = (wide)a[i] + b[i] + over;

		a[i] = (uint64_t)s;
		over = (uint64_t)(s >> 64);
	}
	for (i = 0; i < 4; i++) {
		wide s = (wide)a[i] - count[i] - less;

		t[i] = (uint64_t)s;
		less = (uint64_t)(s >> 64) & 1;
	}
	for (i = 0; i < 4; i++)
		a[i] = (a[i] & -less) | (t[i] & (less - 1));
	wipe(t, sizeof(t));
}

static void
number_read(uint64_t *a, const uint8_t *in)
{
	int i;

	memset(a, 0, 32);
	for (i = 0; i < 32; i++)
		a[i / 8] |= (uint64_t)in[i] << i % 8 * 8;
}

static void
number_write(const uint64_t *a, uint8_t *out)
{
	int i;

	for (i = 0; i < 32; i++)
		out[i] = (uint8_t)(a[i / 8] >> i % 8 * 8);
}

/* a = b times a number with that many bytes, the lowest one first */
static void
number_times(uint64_t *a, const uint64_t *b, const uint8_t *in, int size)
{
	uint64_t some[4];
	int i, j;

	memset(a, 0, 32);
	for (i = 8 * size - 1; i >= 0; i--) {
		uint64_t m = -(uint64_t)(in[i / 8] >> i % 8 & 1);

		for (j = 0; j < 4; j++)
			some[j] = b[j] & m;
		number_add(a, a);
		number_add(a, some);
	}
	wipe(some, sizeof(some));
}

/* ---- Signatures ---- */

/* The secret number, and what makes each signature different */
static void
secret_open(const uint8_t *secret, uint8_t *number, uint8_t *other)
{
	uint8_t h[64];

	hash_of(SHA512, secret, KEY_SIZE, h);
	h[0] &= 248;
	h[31] = (h[31] & 127) | 64;
	memcpy(number, h, 32);
	memcpy(other, h + 32, 32);
	wipe(h, sizeof(h));
}

static const uint64_t number_one[4] = { 1 };

static void
hash_three(const uint8_t *a, const uint8_t *b, const void *text, size_t n,
    uint64_t *to)
{
	uint8_t sum[64];
	struct hash h;

	hash_start(&h, SHA512);
	hash_add(&h, a, 32);
	if (b != NULL)
		hash_add(&h, b, 32);
	hash_add(&h, text, n);
	hash_end(&h, sum);
	number_times(to, number_one, sum, 64);
	wipe(sum, sizeof(sum));
	wipe(&h, sizeof(h));
}

void
sign_public(const uint8_t secret[KEY_SIZE], uint8_t public[KEY_SIZE])
{
	uint8_t number[32], other[32];
	struct point p;
	fe d;

	curve_d(d);
	secret_open(secret, number, other);
	point_base(&p, d);
	point_mul(&p, &p, number, d);
	point_write(&p, public);
	wipe(number, sizeof(number));
	wipe(other, sizeof(other));
	wipe(&p, sizeof(p));
}

void
sign_make(const uint8_t secret[KEY_SIZE], const void *text, size_t n,
    uint8_t sign[SIGN_SIZE])
{
	uint8_t number[32], other[32], public[32], bytes[32];
	uint64_t r[4], k[4], a[4], s[4];
	struct point p;
	fe d;

	curve_d(d);
	secret_open(secret, number, other);
	sign_public(secret, public);
	hash_three(other, NULL, text, n, r);
	number_write(r, bytes);
	point_base(&p, d);
	point_mul(&p, &p, bytes, d);
	point_write(&p, sign);
	hash_three(sign, public, text, n, k);
	/* s = k a + r, where a is the secret number */
	number_times(a, number_one, number, 32);
	number_write(k, bytes);
	number_times(s, a, bytes, 32);
	number_add(s, r);
	number_write(s, sign + 32);
	wipe(number, sizeof(number));
	wipe(other, sizeof(other));
	wipe(bytes, sizeof(bytes));
	wipe(r, sizeof(r));
	wipe(a, sizeof(a));
	wipe(&p, sizeof(p));
}

static bool
is_nowhere(const struct point *p)
{
	return fe_same(p->x, nowhere.x) && fe_same(p->y, p->z);
}

/* It fits if s times the base is r + k times the key's point. */
bool
sign_fits(const uint8_t public[KEY_SIZE], const void *text, size_t n,
    const uint8_t sign[SIGN_SIZE])
{
	static const fe none = { 0 };
	uint8_t bytes[32], back[32];
	uint64_t s[4], k[4];
	struct point p, q;
	bool less = false;
	int i;
	fe d;

	number_read(s, sign + 32);
	for (i = 0; i < 4; i++)
		if (s[i] != count[i])
			less = s[i] < count[i];
	curve_d(d);
	if (!less || !point_read(&p, public, d))
		return false;
	/* No real key is at one of the 8 odd points, or off by one of them. With
	 * such a key, the same signature could fit to other texts. */
	number_write(count, bytes);
	point_mul(&q, &p, bytes, d);
	if (is_nowhere(&p) || !is_nowhere(&q))
		return false;
	hash_three(sign, public, text, n, k);
	number_write(k, bytes);
	fe_sub(p.x, none, p.x);
	fe_mul(p.x, p.x, fe_one);
	fe_mul(p.t, p.x, p.y);
	point_mul(&p, &p, bytes, d);
	point_base(&q, d);
	point_mul(&q, &q, sign + 32, d);
	point_add(&p, &p, &q, d);
	point_write(&p, back);
	return same_secret(back, sign, 32);
}

/* ---- Files with keys ---- */

/* What comes before the key itself says that it's one for Ed25519. */
static const uint8_t public_head[] = { 0x30, 0x2a, 0x30, 5, 6, 3, 0x2b, 0x65,
    0x70, 3, 0x21, 0 };
static const uint8_t secret_head[] = { 0x30, 0x2e, 2, 1, 0, 0x30, 5, 6, 3, 0x2b,
    0x65, 0x70, 4, 0x22, 4, 0x20 };

static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
    "0123456789+/";

bool
key_read(const char *pem, bool secret, uint8_t key[KEY_SIZE])
{
	const char *begin = secret ? "-----BEGIN PRIVATE KEY-----" :
	    "-----BEGIN PUBLIC KEY-----", *p = strstr(pem, begin), *at;
	const uint8_t *head = secret ? secret_head : public_head;
	size_t head_n = secret ? sizeof(secret_head) : sizeof(public_head);
	uint8_t all[sizeof(secret_head) + KEY_SIZE];
	size_t n = 0;
	uint32_t v = 0;
	int bits = 0;
	bool good;

	if (p == NULL)
		return false;
	for (p += strlen(begin); *p != '\0' && *p != '-'; p++) {
		at = strchr(letters, *p);
		if (at == NULL)
			continue;
		v = v << 6 | (uint32_t)(at - letters);
		bits += 6;
		if (bits < 8)
			continue;
		bits -= 8;
		if (n == sizeof(all))
			return false;
		all[n++] = (uint8_t)(v >> bits);
	}
	good = n == head_n + KEY_SIZE && memcmp(all, head, head_n) == 0;
	if (good)
		memcpy(key, all + head_n, KEY_SIZE);
	wipe(all, sizeof(all));
	return good;
}

void
key_write(char pem[PEM_MOST], bool secret, const uint8_t key[KEY_SIZE])
{
	const char *what = secret ? "PRIVATE" : "PUBLIC";
	uint8_t all[sizeof(secret_head) + KEY_SIZE + 2] = { 0 };
	size_t n = secret ? sizeof(secret_head) : sizeof(public_head), i;
	char text[4 * sizeof(all) / 3 + 4], *p = text;

	/* Both sizes, 44 and 48 bytes, and what's missing to a multiple of 3 */
	memcpy(all, secret ? secret_head : public_head, n);
	memcpy(all + n, key, KEY_SIZE);
	n += KEY_SIZE;
	for (i = 0; i < n; i += 3) {
		uint32_t v = (uint32_t)all[i] << 16 | (uint32_t)all[i + 1] << 8 |
		    all[i + 2];

		*p++ = letters[v >> 18];
		*p++ = letters[v >> 12 & 63];
		*p++ = i + 1 < n ? letters[v >> 6 & 63] : '=';
		*p++ = i + 2 < n ? letters[v & 63] : '=';
	}
	*p = '\0';
	snprintf(pem, PEM_MOST, "-----BEGIN %s KEY-----\n%s\n-----END %s KEY-----\n",
	    what, text, what);
	wipe(all, sizeof(all));
	wipe(text, sizeof(text));
}
