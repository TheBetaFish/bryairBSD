/* SPDX-License-Identifier: 0BSD */
/* The curves of SP 800-186, whose numbers are in RFC 5903 as well. Adding points is
 * by the "Complete addition formulas for prime order elliptic curves" of Renes,
 * Costello and Batina, which are right for every two of them, and signing as in
 * FIPS 186-5 and RFC 6979. */
#include <string.h>

#include "crypto.h"
#include "nist.h"

enum { N = NIST_PARTS };

/* p, q, b, and the coordinates of the point that everyone starts from */
static const struct numbers {
	int bits;
	const char *hex[5];
} numbers[] = {
	{ 256, {
		"ffffffff00000001000000000000000000000000ffffffffffffffffffffffff",
		"ffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632551",
		"5ac635d8aa3a93e7b3ebbd55769886bc651d06b0cc53b0f63bce3c3e27d2604b",
		"6b17d1f2e12c4247f8bce6e563a440f277037d812deb33a0f4a13945d898c296",
		"4fe342e2fe1a7f9b8ee7eb4a7c0f9e162bce33576b315ececbb6406837bf51f5",
	} },
	{ 384, {
		"fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffeff"
		"ffffff0000000000000000ffffffff",
		"ffffffffffffffffffffffffffffffffffffffffffffffffc7634d81f4372ddf58"
		"1a0db248b0a77aecec196accc52973",
		"b3312fa7e23ee7e4988e056be3f82d19181d9c6efe8141120314088f5013875ac6"
		"56398d8a2ed19d2a85c8edd3ec2aef",
		"aa87ca22be8b05378eb1c71ef320ad746e1d3b628ba79b9859f741e082542a3855"
		"02f25dbf55296c3a545e3872760ab7",
		"3617de4a96262c6f5d9e98bf9292dc29f8f41dbd289a147ce9da3113b5f0b8c00a"
		"60b1ce1d7e819d7a431d7c90ea0e5f",
	} },
	{ 521, {
		"01ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
		"ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff",
		"01ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
		"fa51868783bf2f966b7fcc0148f709a5d03bb5c9b8899c47aebb6fb71e91386409",
		"0051953eb9618e1c9a1f929a21a0b68540eea2da725b99b315f3b8b489918ef109"
		"e156193951ec7e937b1652c0bd3bb1bf073573df883d2c34f1ef451fd46b503f00",
		"00c6858e06b70404e9cd9e3ecb662395b4429c648139053fb521f828af606b4d3d"
		"baa14b5e77efe75928fe1dc127a2ffa8de3348b3c1856a429bf97e7e31c2e5bd66",
		"011839296a789a3bc0045c8a5fb42c7d1bd998f54449579b446817afbd17273e66"
		"2c97ee72995ef42640c550b9013fad0761353c7086a272c24088be94769fd16650",
	} },
};

static void
read_hex(uint64_t *to, const char *s)
{
	memset(to, 0, N * 8);
	for (size_t n = strlen(s), i = 0; i < n; i++)
		to[(n - 1 - i) / 16] |= (uint64_t)(s[i] <= '9' ? s[i] - '0' :
		    s[i] - 'a' + 10) << ((n - 1 - i) % 16 * 4);
}

const struct nist *
nist_get(int bits)
{
	static struct nist all[3];
	static bool ready[3];
	struct nist *c;
	uint64_t t[N];
	size_t i;

	for (i = 0; i < 3 && numbers[i].bits != bits; i++)
		;
	if (i == 3)
		return NULL;
	c = &all[i];
	if (ready[i])
		return c;
	c->bits = bits;
	c->size = (bits + 7) / 8;
	read_hex(t, numbers[i].hex[0]);
	mod_start(&c->p, t, N);
	read_hex(t, numbers[i].hex[1]);
	mod_start(&c->q, t, N);
	read_hex(t, numbers[i].hex[2]);
	mod_in(&c->p, c->b, t);
	read_hex(t, numbers[i].hex[3]);
	mod_in(&c->p, c->x, t);
	read_hex(t, numbers[i].hex[4]);
	mod_in(&c->p, c->y, t);
	ready[i] = true;
	return c;
}

/* ---- Points ---- */

static void
nowhere(const struct nist *c, struct nist_point *p)
{
	memset(p, 0, sizeof(*p));
	memcpy(p->y, c->p.one, sizeof(p->y));
}

void
nist_base(const struct nist *c, struct nist_point *p)
{
	memcpy(p->x, c->x, sizeof(p->x));
	memcpy(p->y, c->y, sizeof(p->y));
	memcpy(p->z, c->p.one, sizeof(p->z));
}

/* Algorithm 4 of that paper: for curves with -3 */
void
nist_add(const struct nist *c, struct nist_point *r, const struct nist_point *p,
    const struct nist_point *q)
{
	const struct modulus *m = &c->p;
	uint64_t t0[N], t1[N], t2[N], t3[N], t4[N], x[N], y[N], z[N];

	mod_mul(m, t0, p->x, q->x);
	mod_mul(m, t1, p->y, q->y);
	mod_mul(m, t2, p->z, q->z);
	mod_add(m, t3, p->x, p->y);
	mod_add(m, t4, q->x, q->y);
	mod_mul(m, t3, t3, t4);
	mod_add(m, t4, t0, t1);
	mod_sub(m, t3, t3, t4);
	mod_add(m, t4, p->y, p->z);
	mod_add(m, x, q->y, q->z);
	mod_mul(m, t4, t4, x);
	mod_add(m, x, t1, t2);
	mod_sub(m, t4, t4, x);
	mod_add(m, x, p->x, p->z);
	mod_add(m, y, q->x, q->z);
	mod_mul(m, x, x, y);
	mod_add(m, y, t0, t2);
	mod_sub(m, y, x, y);
	mod_mul(m, z, c->b, t2);
	mod_sub(m, x, y, z);
	mod_add(m, z, x, x);
	mod_add(m, x, x, z);
	mod_sub(m, z, t1, x);
	mod_add(m, x, t1, x);
	mod_mul(m, y, c->b, y);
	mod_add(m, t1, t2, t2);
	mod_add(m, t2, t1, t2);
	mod_sub(m, y, y, t2);
	mod_sub(m, y, y, t0);
	mod_add(m, t1, y, y);
	mod_add(m, y, t1, y);
	mod_add(m, t1, t0, t0);
	mod_add(m, t0, t1, t0);
	mod_sub(m, t0, t0, t2);
	mod_mul(m, t1, t4, y);
	mod_mul(m, t2, t0, y);
	mod_mul(m, y, x, z);
	mod_add(m, y, y, t2);
	mod_mul(m, x, t3, x);
	mod_sub(m, x, x, t1);
	mod_mul(m, z, t4, z);
	mod_mul(m, t1, t3, t0);
	mod_add(m, z, z, t1);
	memset(r, 0, sizeof(*r));
	memcpy(r->x, x, (size_t)m->n * 8);
	memcpy(r->y, y, (size_t)m->n * 8);
	memcpy(r->z, z, (size_t)m->n * 8);
}

void
nist_minus(const struct nist *c, struct nist_point *r, const struct nist_point *a)
{
	uint64_t none[N] = { 0 };

	if (r != a)
		*r = *a;
	mod_sub(&c->p, r->y, none, a->y);
}

bool
nist_nowhere(const struct nist *c, const struct nist_point *p)
{
	return big_is_zero(p->z, c->p.n);
}

/* Four bits at a time, and every entry of the table is read for each */
void
nist_mul(const struct nist *c, struct nist_point *r, const struct nist_point *p,
    const uint8_t *times)
{
	struct nist_point table[16], sum, t;
	const uint64_t *from;
	uint64_t *to = (uint64_t *)&t, yes;
	int i, j;
	size_t k;

	nowhere(c, &table[0]);
	table[1] = *p;
	for (i = 2; i < 16; i++)
		nist_add(c, &table[i], &table[i - 1], p);
	nowhere(c, &sum);
	for (i = 0; i < c->size * 2; i++) {
		unsigned four = times[i / 2] >> (i % 2 ? 0 : 4) & 15;

		for (j = 0; j < 4; j++)
			nist_add(c, &sum, &sum, &sum);
		memset(&t, 0, sizeof(t));
		for (j = 0; j < 16; j++) {
			yes = -(uint64_t)(((four ^ (unsigned)j) - 1) >> 31);
			__asm__("" : "+r"(yes));
			from = (const uint64_t *)&table[j];
			for (k = 0; k < sizeof(t) / 8; k++)
				to[k] |= from[k] & yes;
		}
		nist_add(c, &sum, &sum, &t);
	}
	*r = sum;
	wipe(table, sizeof(table));
	wipe(&sum, sizeof(sum));
	wipe(&t, sizeof(t));
}

/* r = 1/a, as a^(m - 2) */
static void
invert(const struct modulus *m, uint64_t *r, const uint64_t *a)
{
	uint64_t e[N], two[N] = { 2 };

	big_sub(e, m->m, two, m->n);
	mod_power(m, r, a, e, m->n);
}

bool
nist_write(const struct nist *c, const struct nist_point *p, uint8_t *x, uint8_t *y)
{
	uint64_t z[N], t[N];

	if (nist_nowhere(c, p))
		return false;
	invert(&c->p, z, p->z);
	mod_mul(&c->p, t, p->x, z);
	mod_out(&c->p, t, t);
	big_write(t, c->p.n, x, (size_t)c->size);
	if (y) {
		mod_mul(&c->p, t, p->y, z);
		mod_out(&c->p, t, t);
		big_write(t, c->p.n, y, (size_t)c->size);
	}
	wipe(z, sizeof(z));
	wipe(t, sizeof(t));
	return true;
}

bool
nist_read(const struct nist *c, struct nist_point *p, const uint8_t *x,
    const uint8_t *y)
{
	const struct modulus *m = &c->p;
	uint64_t t[N], left[N], right[N];

	memset(p, 0, sizeof(*p));
	if (!big_read(t, m->n, x, (size_t)c->size) || !big_less(t, m->m, m->n))
		return false;
	mod_in(m, p->x, t);
	if (!big_read(t, m->n, y, (size_t)c->size) || !big_less(t, m->m, m->n))
		return false;
	mod_in(m, p->y, t);
	memcpy(p->z, m->one, sizeof(p->z));
	mod_mul(m, left, p->y, p->y);
	mod_mul(m, right, p->x, p->x);
	mod_mul(m, right, right, p->x);
	mod_add(m, t, p->x, p->x);
	mod_add(m, t, t, p->x);
	mod_sub(m, right, right, t);
	mod_add(m, right, right, c->b);
	return big_same(left, right, m->n);
}

/* ---- Keys ---- */

/* 1 ... q - 1 */
static bool
read_number(const struct nist *c, uint64_t *to, const uint8_t *p)
{
	bool fits = big_read(to, c->q.n, p, (size_t)c->size);

	fits &= big_less(to, c->q.m, c->q.n);
	fits &= !big_is_zero(to, c->q.n);
	return fits;
}

bool
nist_secret_fits(const struct nist *c, const uint8_t *secret)
{
	uint64_t t[N];
	bool fits = read_number(c, t, secret);

	wipe(t, sizeof(t));
	return fits;
}

void
nist_new_secret(const struct nist *c, uint8_t *secret)
{
	do {
		random_bytes(secret, (size_t)c->size);
		if (c->bits % 8)
			secret[0] &= (1 << c->bits % 8) - 1;
	} while (!nist_secret_fits(c, secret));
}

bool
nist_public(const struct nist *c, const uint8_t *secret, uint8_t *x, uint8_t *y)
{
	struct nist_point p;

	if (!nist_secret_fits(c, secret))
		return false;
	nist_base(c, &p);
	nist_mul(c, &p, &p, secret);
	return nist_write(c, &p, x, y);
}

bool
nist_shared(const struct nist *c, const uint8_t *secret, const uint8_t *x,
    const uint8_t *y, uint8_t *out)
{
	struct nist_point p;
	bool fine;

	if (!nist_secret_fits(c, secret) || !nist_read(c, &p, x, y))
		return false;
	nist_mul(c, &p, &p, secret);
	fine = nist_write(c, &p, out, NULL);
	wipe(&p, sizeof(p));
	return fine;
}

/* As many bits from the front as q has. It's less than 2 * q. */
static void
number_of(const struct nist *c, uint64_t *to, const uint8_t *digest, size_t n)
{
	uint64_t t[N];
	int n_parts = c->q.n;

	if (n > (size_t)c->size)
		n = (size_t)c->size;
	big_read(to, n_parts, digest, n);
	/* None of our hashes has as many bits as 521. */
	big_pick(to, big_less(to, c->q.m, n_parts), to,
	    (big_sub(t, to, c->q.m, n_parts), t), n_parts);
}

/* The number that's different for each signature, as in RFC 6979, 3.2 */
struct pick {
	uint8_t k[HASH_MOST], v[HASH_MOST];
	int hash;
};

static void
mix(struct pick *p, int with, const uint8_t *a, const uint8_t *b, size_t n)
{
	struct hmac h;
	uint8_t c = (uint8_t)with;

	if (with >= 0) {
		hmac_start(&h, p->hash, p->k, (size_t)p->hash);
		hmac_add(&h, p->v, (size_t)p->hash);
		hmac_add(&h, &c, 1);
		if (a) {
			hmac_add(&h, a, n);
			hmac_add(&h, b, n);
		}
		hmac_end(&h, p->k);
	}
	hmac_start(&h, p->hash, p->k, (size_t)p->hash);
	hmac_add(&h, p->v, (size_t)p->hash);
	hmac_end(&h, p->v);
	wipe(&h, sizeof(h));
}

static void
next(const struct nist *c, struct pick *p, uint8_t *to)
{
	int have, n, more = c->size * 8 - c->bits;

	for (have = 0; have < c->size; have += n) {
		mix(p, -1, NULL, NULL, 0);
		n = c->size - have < p->hash ? c->size - have : p->hash;
		memcpy(to + have, p->v, (size_t)n);
	}
	for (n = c->size - 1; more && n >= 0; n--)
		to[n] = (uint8_t)(to[n] >> more | (n ? to[n - 1] << (8 - more) : 0));
}

bool
nist_sign(const struct nist *c, const uint8_t *secret, int hash,
    const uint8_t *digest, uint8_t *r, uint8_t *s)
{
	const struct modulus *q = &c->q;
	struct pick pick;
	struct nist_point p;
	uint64_t d[N], e[N], k[N], t[N];
	uint8_t key[NIST_MOST], text[NIST_MOST];
	size_t size = (size_t)c->size;
	bool fine = false;

	if (!read_number(c, d, secret))
		return false;
	number_of(c, e, digest, (size_t)hash);
	big_write(d, q->n, key, size);
	big_write(e, q->n, text, size);
	pick.hash = hash;
	memset(pick.k, 0, sizeof(pick.k));
	memset(pick.v, 1, sizeof(pick.v));
	mix(&pick, 0, key, text, size);
	mix(&pick, 1, key, text, size);
	mod_in(q, d, d);
	mod_in(q, e, e);
	while (!fine) {
		next(c, &pick, key);
		if (read_number(c, k, key)) {
			nist_base(c, &p);
			nist_mul(c, &p, &p, key);
			nist_write(c, &p, r, NULL);
			big_read(t, q->n, r, size);
			big_rest(t, t, q->n, q->m, q->n);
			big_write(t, q->n, r, size);
			fine = !big_is_zero(t, q->n);
			mod_in(q, t, t);
			mod_mul(q, t, t, d);
			mod_add(q, t, t, e);
			mod_in(q, k, k);
			invert(q, k, k);
			mod_mul(q, t, t, k);
			mod_out(q, t, t);
			big_write(t, q->n, s, size);
			fine &= !big_is_zero(t, q->n);
		}
		if (!fine)
			mix(&pick, 0, NULL, NULL, 0);
	}
	wipe(&pick, sizeof(pick));
	wipe(&p, sizeof(p));
	wipe(d, sizeof(d));
	wipe(k, sizeof(k));
	wipe(t, sizeof(t));
	wipe(key, sizeof(key));
	return true;
}

bool
nist_fits(const struct nist *c, const uint8_t *x, const uint8_t *y,
    const uint8_t *digest, size_t n, const uint8_t *r, const uint8_t *s)
{
	const struct modulus *q = &c->q;
	struct nist_point key, sum;
	uint64_t e[N], u[N], w[N], want[N];
	uint8_t a[NIST_MOST], b[NIST_MOST];
	size_t size = (size_t)c->size;

	if (!read_number(c, want, r) || !read_number(c, w, s) ||
	    !nist_read(c, &key, x, y))
		return false;
	number_of(c, e, digest, n);
	mod_in(q, w, w);
	invert(q, w, w);
	mod_mul(q, e, e, w);			/* only w is inside, so e comes out */
	mod_mul(q, u, want, w);
	big_write(e, q->n, a, size);
	big_write(u, q->n, b, size);
	nist_base(c, &sum);
	nist_mul(c, &sum, &sum, a);
	nist_mul(c, &key, &key, b);
	nist_add(c, &sum, &sum, &key);
	if (!nist_write(c, &sum, a, NULL))
		return false;
	big_read(u, q->n, a, size);
	big_rest(u, u, q->n, q->m, q->n);
	return big_same(u, want, q->n);
}
