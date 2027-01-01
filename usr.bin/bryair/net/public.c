/* SPDX-License-Identifier: 0BSD */
/* X25519 from RFC 7748, P-256 and P-384 from FIPS 186-5 and SEC 1, RSA from
 * RFC 8017 */
#include "crypto.h"

#include <string.h>

typedef unsigned __int128 wide;

enum { RSA_MOST = 128 };		/* times 64 bits */

/* What numbers are calculated with: the remainders of m. rr is 2^(128n) and one
 * is 2^(64n), k is -1/m of 2^64. */
struct field {
	uint64_t m[6], rr[6], one[6], k;
};

/* y^2 = x^3 - 3x + b; q is how many points there are. */
struct curve {
	int n;
	struct field p, q;
	uint64_t b[6], x[6], y[6];
};

#include "curves.h"

/* ---- Big numbers, the lowest 64 bits first ---- */

/* r = a - b, returns what's borrowed. */
static uint64_t
take_away(uint64_t *r, const uint64_t *a, const uint64_t *b, int n)
{
	uint64_t less = 0;
	int i;

	for (i = 0; i < n; i++) {
		wide d = (wide)a[i] - b[i] - less;

		r[i] = (uint64_t)d;
		less = (uint64_t)(d >> 64) & 1;
	}
	return less;
}

/* a if yes is 1, b if it's 0 */
static void
pick(uint64_t *r, uint64_t yes, const uint64_t *a, const uint64_t *b, int n)
{
	uint64_t m = -yes;
	int i;

	for (i = 0; i < n; i++)
		r[i] = (a[i] & m) | (b[i] & ~m);
}

static uint64_t
is_zero(const uint64_t *a, int n)
{
	uint64_t v = 0;
	int i;

	for (i = 0; i < n; i++)
		v |= a[i];
	return ((v | -v) >> 63) ^ 1;
}

static bool
is_same(const uint64_t *a, const uint64_t *b, int n)
{
	return same_secret(a, b, 8 * (size_t)n);
}

/* r = (a + b) % m */
static void
add_mod(uint64_t *r, const uint64_t *a, const uint64_t *b, const uint64_t *m,
    int n)
{
	uint64_t t[RSA_MOST], less[RSA_MOST], over = 0, borrowed;
	int i;

	for (i = 0; i < n; i++) {
		wide s = (wide)a[i] + b[i] + over;

		t[i] = (uint64_t)s;
		over = (uint64_t)(s >> 64);
	}
	borrowed = take_away(less, t, m, n);
	pick(r, over | (borrowed ^ 1), less, t, n);
}

/* r = a * b / 2^(64n) % m, the way of Montgomery */
static void
mont_mul(uint64_t *r, const uint64_t *a, const uint64_t *b, const uint64_t *m,
    uint64_t k, int n)
{
	uint64_t t[RSA_MOST + 2], less[RSA_MOST], borrowed;
	int i, j;

	memset(t, 0, 8 * (size_t)(n + 2));
	for (i = 0; i < n; i++) {
		uint64_t over = 0, f;
		wide s;

		for (j = 0; j < n; j++) {
			s = (wide)a[j] * b[i] + t[j] + over;
			t[j] = (uint64_t)s;
			over = (uint64_t)(s >> 64);
		}
		s = (wide)t[n] + over;
		t[n] = (uint64_t)s;
		t[n + 1] = (uint64_t)(s >> 64);
		f = t[0] * k;
		over = (uint64_t)(((wide)f * m[0] + t[0]) >> 64);
		for (j = 1; j < n; j++) {
			s = (wide)f * m[j] + t[j] + over;
			t[j - 1] = (uint64_t)s;
			over = (uint64_t)(s >> 64);
		}
		s = (wide)t[n] + over;
		t[n - 1] = (uint64_t)s;
		t[n] = t[n + 1] + (uint64_t)(s >> 64);
	}
	borrowed = take_away(less, t, m, n);
	pick(r, t[n] | (borrowed ^ 1), less, t, n);
}

/* False if there's more than fits */
static bool
from_bytes(uint64_t *r, int n, const uint8_t *p, size_t size)
{
	size_t i;

	while (size > 8 * (size_t)n && *p == 0) {
		p++;
		size--;
	}
	if (size > 8 * (size_t)n)
		return false;
	memset(r, 0, 8 * (size_t)n);
	for (i = 0; i < size; i++)
		r[i / 8] |= (uint64_t)p[size - 1 - i] << 8 * (i % 8);
	return true;
}

static void
to_bytes(const uint64_t *a, uint8_t *p, size_t size)
{
	size_t i;

	for (i = 0; i < size; i++)
		p[size - 1 - i] = (uint8_t)(a[i / 8] >> 8 * (i % 8));
}

/* ---- The curves ---- */

/* x / z and y / z, all of them times 2^(64n) */
struct point {
	uint64_t x[6], y[6], z[6];
};

static void
mul(const struct curve *c, uint64_t *r, const uint64_t *a, const uint64_t *b)
{
	mont_mul(r, a, b, c->p.m, c->p.k, c->n);
}

static void
add(const struct curve *c, uint64_t *r, const uint64_t *a, const uint64_t *b)
{
	add_mod(r, a, b, c->p.m, c->n);
}

static void
sub(const struct curve *c, uint64_t *r, const uint64_t *a, const uint64_t *b)
{
	uint64_t t[6], more[6], less = take_away(t, a, b, c->n), over = 0;
	int i;

	for (i = 0; i < c->n; i++) {
		wide s = (wide)t[i] + c->p.m[i] + over;

		more[i] = (uint64_t)s;
		over = (uint64_t)(s >> 64);
	}
	pick(r, less, more, t, c->n);
}

static void
thrice(const struct curve *c, uint64_t *r, const uint64_t *a)
{
	uint64_t t[6];

	add(c, t, a, a);
	add(c, r, t, a);
}

/* a1 b2 + a2 b1, when a1 a2 and b1 b2 are known */
static void
crossed(const struct curve *c, uint64_t *r, const uint64_t *a1, const uint64_t
    *b1, const uint64_t *a2, const uint64_t *b2, const uint64_t *aa, const
    uint64_t *bb)
{
	uint64_t s[6], t[6];

	add(c, s, a1, b1);
	add(c, t, a2, b2);
	mul(c, s, s, t);
	sub(c, s, s, aa);
	sub(c, r, s, bb);
}

/* The sum of any two points, also of the same, with the complete formulas of
 * Renes, Costello and Batina (2016). No case is special, so there's nothing to
 * be seen from outside. */
static void
point_add(const struct curve *c, struct point *r, const struct point *p,
    const struct point *q)
{
	uint64_t xx[6], yy[6], zz[6], xy[6], yz[6], xz[6], t[6], u[6], v[6],
	    w[6], s[6];

	mul(c, xx, p->x, q->x);
	mul(c, yy, p->y, q->y);
	mul(c, zz, p->z, q->z);
	crossed(c, xy, p->x, p->y, q->x, q->y, xx, yy);
	crossed(c, yz, p->y, p->z, q->y, q->z, yy, zz);
	crossed(c, xz, p->x, p->z, q->x, q->z, xx, zz);
	mul(c, t, c->b, zz);		/* t = 3 (xz - b zz) */
	sub(c, t, xz, t);
	thrice(c, t, t);
	add(c, u, yy, t);		/* u = yy + t, v = yy - t */
	sub(c, v, yy, t);
	thrice(c, zz, zz);
	mul(c, t, c->b, xz);		/* t = 3 (b xz - 3 zz - xx) */
	sub(c, t, t, zz);
	sub(c, t, t, xx);
	thrice(c, t, t);
	thrice(c, w, xx);		/* w = 3 xx - 3 zz */
	sub(c, w, w, zz);
	mul(c, r->x, xy, u);
	mul(c, s, yz, t);
	sub(c, r->x, r->x, s);
	mul(c, r->y, u, v);
	mul(c, s, w, t);
	add(c, r->y, r->y, s);
	mul(c, r->z, yz, v);
	mul(c, s, xy, w);
	add(c, r->z, r->z, s);
}

static void
point_none(const struct curve *c, struct point *p)
{
	memset(p, 0, sizeof(*p));
	memcpy(p->y, c->p.one, sizeof(p->y));
}

/* r = p times k. Each step looks at all 16 points it might need. */
static void
point_mul(const struct curve *c, struct point *r, const struct point *p,
    const uint64_t *k)
{
	struct point some[16], t, sum;
	int i, j;

	point_none(c, &some[0]);
	for (i = 1; i < 16; i++)
		point_add(c, &some[i], &some[i - 1], p);
	point_none(c, &sum);
	for (i = 16 * c->n - 1; i >= 0; i--) {
		uint64_t want = k[i / 16] >> 4 * (i % 16) & 15;

		for (j = 0; j < 4; j++)
			point_add(c, &sum, &sum, &sum);
		memset(&t, 0, sizeof(t));
		for (j = 0; j < 16; j++) {
			uint64_t other = want ^ (uint64_t)j, yes = (other - 1)
			    >> 63;

			pick(t.x, yes, some[j].x, t.x, c->n);
			pick(t.y, yes, some[j].y, t.y, c->n);
			pick(t.z, yes, some[j].z, t.z, c->n);
		}
		point_add(c, &sum, &sum, &t);
	}
	*r = sum;
	wipe(some, sizeof(some));
	wipe(&sum, sizeof(sum));
	wipe(&t, sizeof(t));
}

/* 1 / a is a^(m - 2). m isn't a secret. */
static void
invert(const struct field *f, int n, uint64_t *r, const uint64_t *a)
{
	const uint64_t two[6] = { 2 };
	uint64_t e[6], v[6];
	int i;

	take_away(e, f->m, two, n);
	memcpy(v, f->one, sizeof(v));
	for (i = 64 * n - 1; i >= 0; i--) {
		mont_mul(v, v, v, f->m, f->k, n);
		if (e[i / 64] >> i % 64 & 1)
			mont_mul(v, v, a, f->m, f->k, n);
	}
	memcpy(r, v, 8 * (size_t)n);
}

/* As plain numbers. False for the point that's no point */
static bool
point_plain(const struct curve *c, const struct point *p, uint64_t *x,
    uint64_t *y)
{
	const uint64_t one[6] = { 1 };
	uint64_t z[6];

	if (is_zero(p->z, c->n))
		return false;
	invert(&c->p, c->n, z, p->z);
	mul(c, x, p->x, z);
	mul(c, x, x, one);
	if (y != NULL) {
		mul(c, y, p->y, z);
		mul(c, y, y, one);
	}
	return true;
}

/* False if it isn't on the curve. */
static bool
point_read(const struct curve *c, struct point *p, const uint8_t *from,
    size_t n)
{
	size_t size = 8 * (size_t)c->n;
	uint64_t l[6], r[6], t[6];

	if (n != 1 + 2 * size || from[0] != 4)
		return false;
	from_bytes(p->x, c->n, from + 1, size);
	from_bytes(p->y, c->n, from + 1 + size, size);
	if (!take_away(t, p->x, c->p.m, c->n) ||
	    !take_away(t, p->y, c->p.m, c->n))
		return false;
	mul(c, p->x, p->x, c->p.rr);
	mul(c, p->y, p->y, c->p.rr);
	memcpy(p->z, c->p.one, sizeof(p->z));
	mul(c, l, p->y, p->y);
	mul(c, r, p->x, p->x);
	mul(c, r, r, p->x);
	thrice(c, t, p->x);
	sub(c, r, r, t);
	add(c, r, r, c->b);
	return is_same(l, r, c->n);
}

static void
point_base(const struct curve *c, struct point *p)
{
	memcpy(p->x, c->x, sizeof(p->x));
	memcpy(p->y, c->y, sizeof(p->y));
	memcpy(p->z, c->p.one, sizeof(p->z));
}

/* A number for DER: no needless zeros, not negative */
static bool
der_number(const uint8_t **p, size_t *n, uint64_t *to, int limbs)
{
	size_t size;

	if (*n < 3 || (*p)[0] != 2 || (*p)[1] > 127 || (*p)[1] == 0)
		return false;
	size = (*p)[1];
	if (size > *n - 2 || (*p)[2] > 127 || (size > 1 && (*p)[2] == 0 &&
	    (*p)[3] < 128) || !from_bytes(to, limbs, *p + 2, size))
		return false;
	*p += 2 + size;
	*n -= 2 + size;
	return true;
}

static bool
ecdsa_fits(const struct curve *c, const struct public_key *key, int hash,
    const uint8_t *digest, const uint8_t *sig, size_t n)
{
	size_t size = 8 * (size_t)c->n;
	uint64_t r[6], s[6], e[6], u[6], t[6];
	struct point p, g;

	if (n < 2 || sig[0] != 0x30 || sig[1] != n - 2 || n - 2 > 127)
		return false;
	sig += 2;
	n -= 2;
	if (!der_number(&sig, &n, r, c->n) || !der_number(&sig, &n, s, c->n) ||
	    n != 0 || is_zero(r, c->n) || is_zero(s, c->n) ||
	    !take_away(t, r, c->q.m, c->n) || !take_away(t, s, c->q.m, c->n) ||
	    !point_read(c, &p, key->a, key->a_n))
		return false;
	from_bytes(e, c->n, digest, (size_t)hash < size ? (size_t)hash : size);
	if (!take_away(t, e, c->q.m, c->n))
		memcpy(e, t, sizeof(e));
	/* s becomes 1 / s. The products are plain numbers after that. */
	mont_mul(s, s, c->q.rr, c->q.m, c->q.k, c->n);
	invert(&c->q, c->n, s, s);
	mont_mul(u, r, s, c->q.m, c->q.k, c->n);
	point_mul(c, &p, &p, u);
	mont_mul(u, e, s, c->q.m, c->q.k, c->n);
	point_base(c, &g);
	point_mul(c, &g, &g, u);
	point_add(c, &p, &p, &g);
	if (!point_plain(c, &p, u, NULL))
		return false;
	if (!take_away(t, u, c->q.m, c->n))
		memcpy(u, t, sizeof(u));
	return is_same(u, r, c->n);
}

/* ---- X25519 ---- */

/* 5 times 51 bits, of 2^255 - 19 */
typedef uint64_t fe[5];

#define LOW51 (((uint64_t)1 << 51) - 1)

static void
fe_carry(fe r, wide t[5])
{
	int i;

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
fe_mul(fe r, const fe a, const fe b)
{
	wide t[5] = { 0 };
	int i, j;

	for (i = 0; i < 5; i++)
		for (j = 0; j < 5; j++)
			t[(i + j) % 5] += (wide)a[i] * (i + j < 5 ? b[j] :
			    b[j] * 19);
	fe_carry(r, t);
}

static void
fe_small(fe r, const fe a, uint64_t by)
{
	wide t[5];
	int i;

	for (i = 0; i < 5; i++)
		t[i] = (wide)a[i] * by;
	fe_carry(r, t);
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
fe_swap(uint64_t yes, fe a, fe b)
{
	int i;

	for (i = 0; i < 5; i++) {
		uint64_t t = (a[i] ^ b[i]) & -yes;

		a[i] ^= t;
		b[i] ^= t;
	}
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

static void
x25519(const uint8_t *secret, const uint8_t *point, uint8_t *out)
{
	fe x1 = { 0 }, x2 = { 1 }, z2 = { 0 }, x3, z3 = { 1 }, a, b, c, d, e, s;
	uint8_t k[32];
	uint64_t last = 0;
	int i, j;

	memcpy(k, secret, 32);
	k[0] &= 248;
	k[31] = (k[31] & 127) | 64;
	for (i = 0; i < 255; i++)
		x1[i / 51] |= (uint64_t)(point[i / 8] >> i % 8 & 1) << i % 51;
	memcpy(x3, x1, sizeof(x3));
	for (i = 254; i >= 0; i--) {
		uint64_t bit = k[i / 8] >> i % 8 & 1;

		fe_swap(bit ^ last, x2, x3);
		fe_swap(bit ^ last, z2, z3);
		last = bit;
		fe_add(a, x2, z2);
		fe_sub(b, x2, z2);
		fe_add(c, x3, z3);
		fe_sub(d, x3, z3);
		fe_mul(d, d, a);
		fe_mul(c, c, b);
		fe_add(x3, d, c);
		fe_mul(x3, x3, x3);
		fe_sub(z3, d, c);
		fe_mul(z3, z3, z3);
		fe_mul(z3, z3, x1);
		fe_mul(a, a, a);
		fe_mul(b, b, b);
		fe_mul(x2, a, b);
		fe_sub(e, a, b);
		fe_small(s, e, 121665);
		fe_add(s, s, a);
		fe_mul(z2, e, s);
	}
	fe_swap(last, x2, x3);
	fe_swap(last, z2, z3);
	/* 1 / z is z^(2^255 - 21), whose bits are all 1 but the 2nd and 4th. */
	memcpy(a, z2, sizeof(a));
	for (j = 253; j >= 0; j--) {
		fe_mul(a, a, a);
		if (j != 2 && j != 4)
			fe_mul(a, a, z2);
	}
	fe_mul(x2, x2, a);
	fe_to_bytes(x2, out);
	wipe(k, sizeof(k));
	wipe(x2, sizeof(x2));
	wipe(z2, sizeof(z2));
	wipe(x3, sizeof(x3));
	wipe(z3, sizeof(z3));
}

/* ---- Agreeing on a secret ---- */

void
exchange_start(struct exchange *e, enum group group)
{
	static const uint8_t nine[32] = { 9 };
	const struct curve *c = group == P256 ? &p256 : &p384;
	size_t size = 8 * (size_t)c->n;
	uint64_t k[6], t[6], x[6], y[6];
	struct point p;

	memset(e, 0, sizeof(*e));
	e->group = group;
	if (group == X25519) {
		random_bytes(e->secret, 32);
		x25519(e->secret, nine, e->open);
		e->open_n = 32;
		return;
	}
	do {
		random_bytes(e->secret, size);
		from_bytes(k, c->n, e->secret, size);
	} while (is_zero(k, c->n) || !take_away(t, k, c->q.m, c->n));
	point_base(c, &p);
	point_mul(c, &p, &p, k);
	point_plain(c, &p, x, y);
	e->open[0] = 4;
	to_bytes(x, e->open + 1, size);
	to_bytes(y, e->open + 1 + size, size);
	e->open_n = 1 + 2 * size;
	wipe(k, sizeof(k));
	wipe(t, sizeof(t));
}

size_t
exchange_end(const struct exchange *e, const uint8_t *theirs, size_t n,
    uint8_t *secret)
{
	static const uint8_t none[32];
	const struct curve *c = e->group == P256 ? &p256 : &p384;
	size_t size = 8 * (size_t)c->n;
	uint64_t k[6], x[6];
	struct point p;
	bool ok;

	if (e->group == X25519) {
		if (n != 32)
			return 0;
		x25519(e->secret, theirs, secret);
		return same_secret(secret, none, 32) ? 0 : 32;
	}
	if (!point_read(c, &p, theirs, n))
		return 0;
	from_bytes(k, c->n, e->secret, size);
	point_mul(c, &p, &p, k);
	ok = point_plain(c, &p, x, NULL);
	if (ok)
		to_bytes(x, secret, size);
	wipe(k, sizeof(k));
	wipe(x, sizeof(x));
	wipe(&p, sizeof(p));
	return ok ? size : 0;
}

/* ---- RSA ---- */

/* out = sig^e % n, as many bytes as n has. Everything here is public. */
static size_t
rsa_open(const struct public_key *key, const uint8_t *sig, size_t sig_n,
    uint8_t *out)
{
	uint64_t m[RSA_MOST], s[RSA_MOST], rr[RSA_MOST], v[RSA_MOST],
	    one[RSA_MOST] = { 1 }, t[RSA_MOST], e[1], k = 1;
	const uint8_t *p = key->a;
	size_t size = key->a_n;
	int n, i;

	while (size > 0 && *p == 0) {
		p++;
		size--;
	}
	/* Less than 2048 bits isn't safe any more. */
	if (size < 256 || size > 8 * RSA_MOST || sig_n != size ||
	    (p[size - 1] & 1) == 0)
		return 0;
	n = (int)((size + 7) / 8);
	if (!from_bytes(m, n, p, size) || !from_bytes(s, n, sig, sig_n) ||
	    !from_bytes(e, 1, key->b, key->b_n) || e[0] < 3 ||
	    (e[0] & 1) == 0 || !take_away(t, s, m, n))
		return 0;
	for (i = 0; i < 6; i++)		/* each time twice as many bits */
		k *= 2 - m[0] * k;
	k = -k;
	memcpy(rr, one, sizeof(rr));
	for (i = 0; i < 128 * n; i++)
		add_mod(rr, rr, rr, m, n);
	mont_mul(s, s, rr, m, k, n);
	memcpy(v, s, sizeof(v));
	for (i = 62; e[0] >> (i + 1) == 0; i--)
		;
	for (; i >= 0; i--) {
		mont_mul(v, v, v, m, k, n);
		if (e[0] >> i & 1)
			mont_mul(v, v, s, m, k, n);
	}
	mont_mul(v, v, one, m, k, n);
	to_bytes(v, out, size);
	return size;
}

static bool
pkcs1_fits(const uint8_t *got, size_t n, int hash, const uint8_t *digest)
{
	uint8_t about[19] = { 0x30, 0x11, 0x30, 0x0d, 0x06, 0x09, 0x60, 0x86,
	    0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x01, 0x05, 0x00, 0x04, 0x00 },
	    want[8 * RSA_MOST];
	size_t end = n - sizeof(about) - (size_t)hash;

	about[1] = (uint8_t)(0x11 + hash);
	about[14] = hash == SHA256 ? 1 : hash == SHA384 ? 2 : 3;
	about[18] = (uint8_t)hash;
	memset(want, 0xff, n);
	want[0] = 0;
	want[1] = 1;
	want[end - 1] = 0;
	memcpy(want + end, about, sizeof(about));
	memcpy(want + end + sizeof(about), digest, (size_t)hash);
	return memcmp(want, got, n) == 0;
}

/* The salt is as long as the hash, as TLS and certificates have it. */
static bool
pss_fits(uint8_t *got, size_t n, int bits, int hash, const uint8_t *digest)
{
	size_t size = (size_t)hash, db_n, i, k;
	uint8_t mask[HASH_MOST], at[4] = { 0 }, zero[8] = { 0 };
	struct hash h;
	const uint8_t *seal;

	/* If the highest byte has no bits to spare, it isn't used. */
	if ((bits - 1) % 8 == 0) {
		if (*got++ != 0)
			return false;
		n--;
	}
	if (n < 2 * size + 2 || got[n - 1] != 0xbc)
		return false;
	db_n = n - size - 1;
	seal = got + db_n;
	if ((bits - 1) % 8 != 0 && got[0] >> (bits - 1) % 8 != 0)
		return false;
	for (i = 0; i < db_n; i += size) {
		at[2] = (uint8_t)(i / size >> 8);
		at[3] = (uint8_t)(i / size);
		hash_start(&h, hash);
		hash_add(&h, seal, size);
		hash_add(&h, at, 4);
		hash_end(&h, mask);
		for (k = 0; k < size && i + k < db_n; k++)
			got[i + k] ^= mask[k];
	}
	if ((bits - 1) % 8 != 0)
		got[0] &= (uint8_t)((1 << (bits - 1) % 8) - 1);
	for (i = 0; i < db_n - size - 1; i++)
		if (got[i] != 0)
			return false;
	if (got[i] != 1)
		return false;
	hash_start(&h, hash);
	hash_add(&h, zero, 8);
	hash_add(&h, digest, size);
	hash_add(&h, got + i + 1, size);
	hash_end(&h, mask);
	return memcmp(mask, seal, size) == 0;
}

static bool
rsa_fits(const struct public_key *key, bool pss, int hash,
    const uint8_t *digest, const uint8_t *sig, size_t sig_n)
{
	uint8_t got[8 * RSA_MOST];
	const uint8_t *p = key->a;
	size_t n = rsa_open(key, sig, sig_n, got);
	int bits, top;

	if (n == 0)
		return false;
	if (!pss)
		return pkcs1_fits(got, n, hash, digest);
	while (*p == 0)
		p++;
	for (bits = 8 * (int)n, top = *p; top < 128; top <<= 1)
		bits--;
	return pss_fits(got, n, bits, hash, digest);
}

bool
signature_fits(const struct public_key *key, enum sig_kind kind, int hash,
    const uint8_t *digest, const uint8_t *sig, size_t n)
{
	switch (key->kind) {
	case KEY_RSA:
		return kind != SIG_ECDSA && rsa_fits(key, kind == SIG_PSS,
		    hash, digest, sig, n);
	case KEY_P256:
		return kind == SIG_ECDSA && ecdsa_fits(&p256, key, hash,
		    digest, sig, n);
	case KEY_P384:
		return kind == SIG_ECDSA && ecdsa_fits(&p384, key, hash,
		    digest, sig, n);
	case KEY_NONE:
		break;
	}
	return false;
}
