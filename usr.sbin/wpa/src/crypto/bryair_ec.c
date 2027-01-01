/* SPDX-License-Identifier: 0BSD */
/* The numbers and curves that WPA3 needs, out of usr.bin/bryair/net: what crypto.h
 * says about crypto_bignum and crypto_ec. Without OpenSSL, wpa_supplicant has neither. */
#include "includes.h"

#include "common.h"
#include "crypto.h"

#include "big.h"
#include "nist.h"

enum { PARTS = 8192 / 64 + 1 };		/* The largest groups have 8192 bits. */

struct crypto_bignum {
	uint64_t v[PARTS];
};

/* How many parts are in use, at least one. For a modulus, which isn't secret. */
static int
parts(const struct crypto_bignum *a)
{
	int n = PARTS;

	while (n > 1 && a->v[n - 1] == 0)
		n--;
	return n;
}

struct crypto_bignum *
crypto_bignum_init(void)
{
	return os_zalloc(sizeof(struct crypto_bignum));
}

struct crypto_bignum *
crypto_bignum_init_set(const u8 *buf, size_t len)
{
	struct crypto_bignum *a = crypto_bignum_init();

	if (a && !big_read(a->v, PARTS, buf, len)) {
		os_free(a);
		a = NULL;
	}
	return a;
}

struct crypto_bignum *
crypto_bignum_init_uint(unsigned int val)
{
	struct crypto_bignum *a = crypto_bignum_init();

	if (a)
		a->v[0] = val;
	return a;
}

void
crypto_bignum_deinit(struct crypto_bignum *a, int clear)
{
	if (a && clear)
		forced_memzero(a, sizeof(*a));
	os_free(a);
}

int
crypto_bignum_to_bin(const struct crypto_bignum *a, u8 *buf, size_t buflen,
    size_t padlen)
{
	size_t n = padlen;

	/* Most say how long it's to be, and then it doesn't show how long it is. */
	if (!n || !big_write(a->v, PARTS, buf, n <= buflen ? n : 0))
		n = (size_t)(big_bits(a->v, PARTS) + 7) / 8;
	if (n < padlen)
		n = padlen;
	if (n > buflen || !big_write(a->v, PARTS, buf, n))
		return -1;
	return (int)n;
}

int
crypto_bignum_rand(struct crypto_bignum *r, const struct crypto_bignum *m)
{
	int n = parts(m), bits = big_bits(m->v, PARTS) % 64;
	struct crypto_bignum t;

	if (crypto_bignum_is_zero(m))
		return -1;
	os_memset(&t, 0, sizeof(t));
	do {
		if (os_get_random((u8 *)t.v, (size_t)n * 8) < 0)
			return -1;
		if (bits)
			t.v[n - 1] &= ((uint64_t)1 << bits) - 1;
	} while (!big_less(t.v, m->v, n));
	*r = t;
	forced_memzero(&t, sizeof(t));
	return 0;
}

int
crypto_bignum_add(const struct crypto_bignum *a, const struct crypto_bignum *b,
    struct crypto_bignum *c)
{
	return big_add(c->v, a->v, b->v, PARTS) ? -1 : 0;
}

int
crypto_bignum_sub(const struct crypto_bignum *a, const struct crypto_bignum *b,
    struct crypto_bignum *c)
{
	return big_sub(c->v, a->v, b->v, PARTS) ? -1 : 0;	/* None is below 0. */
}

int
crypto_bignum_mod(const struct crypto_bignum *a, const struct crypto_bignum *b,
    struct crypto_bignum *c)
{
	struct crypto_bignum t;

	if (crypto_bignum_is_zero(b))
		return -1;
	os_memset(&t, 0, sizeof(t));
	big_rest(t.v, a->v, PARTS, b->v, parts(b));
	*c = t;
	forced_memzero(&t, sizeof(t));
	return 0;
}

/* Nobody asks for this with a secret. */
int
crypto_bignum_div(const struct crypto_bignum *a, const struct crypto_bignum *b,
    struct crypto_bignum *c)
{
	struct crypto_bignum rest, q;

	if (crypto_bignum_is_zero(b) || b->v[PARTS - 1] >> 63)
		return -1;
	os_memset(&rest, 0, sizeof(rest));
	os_memset(&q, 0, sizeof(q));
	for (int i = PARTS * 64 - 1; i >= 0; i--) {
		big_add(rest.v, rest.v, rest.v, PARTS);
		rest.v[0] |= a->v[i / 64] >> i % 64 & 1;
		if (!big_less(rest.v, b->v, PARTS)) {
			big_sub(rest.v, rest.v, b->v, PARTS);
			q.v[i / 64] |= (uint64_t)1 << i % 64;
		}
	}
	*c = q;
	return 0;
}

/* x and y are inside of m after this. False if m is even. */
struct two {
	struct modulus m;
	uint64_t x[PARTS], y[PARTS];
};

static struct two *
inside(const struct crypto_bignum *a, const struct crypto_bignum *b,
    const struct crypto_bignum *m)
{
	struct two *t = os_zalloc(sizeof(*t));
	struct crypto_bignum r;

	if (!t || !mod_start(&t->m, m->v, parts(m)) ||
	    crypto_bignum_mod(a, m, &r) < 0) {
		os_free(t);
		return NULL;
	}
	mod_in(&t->m, t->x, r.v);
	if (b && crypto_bignum_mod(b, m, &r) == 0)
		mod_in(&t->m, t->y, r.v);
	forced_memzero(&r, sizeof(r));
	return t;
}

/* Takes x out again, as the result. */
static int
outside(struct two *t, struct crypto_bignum *r)
{
	os_memset(r, 0, sizeof(*r));
	mod_out(&t->m, r->v, t->x);
	bin_clear_free(t, sizeof(*t));
	return 0;
}

int
crypto_bignum_exptmod(const struct crypto_bignum *a, const struct crypto_bignum *b,
    const struct crypto_bignum *c, struct crypto_bignum *d)
{
	struct two *t = inside(a, NULL, c);
	int n = parts(b) > parts(c) ? parts(b) : parts(c);

	if (!t)
		return -1;
	mod_power(&t->m, t->x, t->x, b->v, n);
	return outside(t, d);
}

/* a^(b - 2), which is right when b is a prime: all that are asked for are. */
int
crypto_bignum_inverse(const struct crypto_bignum *a, const struct crypto_bignum *b,
    struct crypto_bignum *c)
{
	struct crypto_bignum two = { { 2 } }, e, r, check;

	if (crypto_bignum_sub(b, &two, &e) < 0 ||
	    crypto_bignum_exptmod(a, &e, b, &r) < 0 ||
	    crypto_bignum_mulmod(a, &r, b, &check) < 0 || !crypto_bignum_is_one(&check))
		return -1;
	*c = r;
	return 0;
}

int
crypto_bignum_addmod(const struct crypto_bignum *a, const struct crypto_bignum *b,
    const struct crypto_bignum *c, struct crypto_bignum *d)
{
	struct two *t = inside(a, b, c);

	if (!t)
		return -1;
	mod_add(&t->m, t->x, t->x, t->y);
	return outside(t, d);
}

int
crypto_bignum_mulmod(const struct crypto_bignum *a, const struct crypto_bignum *b,
    const struct crypto_bignum *c, struct crypto_bignum *d)
{
	struct two *t = inside(a, b, c);

	if (!t)
		return -1;
	mod_mul(&t->m, t->x, t->x, t->y);
	return outside(t, d);
}

int
crypto_bignum_sqrmod(const struct crypto_bignum *a, const struct crypto_bignum *b,
    struct crypto_bignum *c)
{
	return crypto_bignum_mulmod(a, a, b, c);
}

int
crypto_bignum_rshift(const struct crypto_bignum *a, int n, struct crypto_bignum *r)
{
	int whole = n / 64, bits = n % 64;

	if (n < 0)
		return -1;
	for (int i = 0; i < PARTS; i++) {
		uint64_t low = i + whole < PARTS ? a->v[i + whole] : 0,
		    high = i + whole + 1 < PARTS ? a->v[i + whole + 1] : 0;

		r->v[i] = bits ? low >> bits | high << (64 - bits) : low;
	}
	return 0;
}

int
crypto_bignum_cmp(const struct crypto_bignum *a, const struct crypto_bignum *b)
{
	return big_less(a->v, b->v, PARTS) ? -1 : big_less(b->v, a->v, PARTS);
}

int
crypto_bignum_is_zero(const struct crypto_bignum *a)
{
	return big_is_zero(a->v, PARTS);
}

int
crypto_bignum_is_one(const struct crypto_bignum *a)
{
	return a->v[0] == 1 && big_is_zero(a->v + 1, PARTS - 1);
}

int
crypto_bignum_is_odd(const struct crypto_bignum *a)
{
	return (int)(a->v[0] & 1);
}

/* a^((p - 1) / 2), by Euler. Which one it is must not show in the time. */
int
crypto_bignum_legendre(const struct crypto_bignum *a, const struct crypto_bignum *p)
{
	struct crypto_bignum e, r;
	unsigned one, zero;

	if (!crypto_bignum_is_odd(p) || crypto_bignum_rshift(p, 1, &e) < 0 ||
	    crypto_bignum_exptmod(a, &e, p, &r) < 0)
		return -2;
	one = (unsigned)(big_is_zero(r.v + 1, PARTS - 1) &
	    big_same(r.v, (const uint64_t[1]){ 1 }, 1));
	zero = (unsigned)big_is_zero(r.v, PARTS);
	forced_memzero(&r, sizeof(r));
	return (int)(2 * one + zero) - 1;
}

/* ---- Curves ---- */

struct crypto_ec_point {
	struct nist_point p;
};

struct crypto_ec {
	const struct nist *c;
	struct crypto_bignum prime, order, a, b;
	struct crypto_ec_point base;
};

static void
set(struct crypto_bignum *to, const uint64_t *v, int n)
{
	os_memcpy(to->v, v, (size_t)n * 8);
}

struct crypto_ec *
crypto_ec_init(int group)
{
	const struct nist *c = nist_get(group == 19 ? 256 : group == 20 ? 384 :
	    group == 21 ? 521 : 0);
	struct crypto_bignum three = { { 3 } };
	struct crypto_ec *e;

	if (!c || !(e = os_zalloc(sizeof(*e))))
		return NULL;
	e->c = c;
	set(&e->prime, c->p.m, c->p.n);
	set(&e->order, c->q.m, c->q.n);
	crypto_bignum_sub(&e->prime, &three, &e->a);
	mod_out(&c->p, e->b.v, c->b);
	nist_base(c, &e->base.p);
	return e;
}

void
crypto_ec_deinit(struct crypto_ec *e)
{
	os_free(e);
}

size_t
crypto_ec_prime_len(struct crypto_ec *e)
{
	return (size_t)e->c->size;
}

size_t
crypto_ec_prime_len_bits(struct crypto_ec *e)
{
	return (size_t)e->c->bits;
}

size_t
crypto_ec_order_len(struct crypto_ec *e)
{
	return (size_t)e->c->size;
}

const struct crypto_bignum *
crypto_ec_get_prime(struct crypto_ec *e)
{
	return &e->prime;
}

const struct crypto_bignum *
crypto_ec_get_order(struct crypto_ec *e)
{
	return &e->order;
}

const struct crypto_bignum *
crypto_ec_get_a(struct crypto_ec *e)
{
	return &e->a;
}

const struct crypto_bignum *
crypto_ec_get_b(struct crypto_ec *e)
{
	return &e->b;
}

const struct crypto_ec_point *
crypto_ec_get_generator(struct crypto_ec *e)
{
	return &e->base;
}

struct crypto_ec_point *
crypto_ec_point_init(struct crypto_ec *e)
{
	struct crypto_ec_point *p = os_zalloc(sizeof(*p));

	if (p)
		nist_none(e->c, &p->p);
	return p;
}

void
crypto_ec_point_deinit(struct crypto_ec_point *p, int clear)
{
	if (p && clear)
		forced_memzero(p, sizeof(*p));
	os_free(p);
}

int
crypto_ec_point_to_bin(struct crypto_ec *e, const struct crypto_ec_point *p, u8 *x,
    u8 *y)
{
	u8 tx[NIST_MOST], ty[NIST_MOST];

	if (!nist_write(e->c, &p->p, tx, ty))
		return -1;
	if (x)
		os_memcpy(x, tx, (size_t)e->c->size);
	if (y)
		os_memcpy(y, ty, (size_t)e->c->size);
	forced_memzero(tx, sizeof(tx));
	forced_memzero(ty, sizeof(ty));
	return 0;
}

int
crypto_ec_point_x(struct crypto_ec *e, const struct crypto_ec_point *p,
    struct crypto_bignum *x)
{
	u8 t[NIST_MOST];

	if (crypto_ec_point_to_bin(e, p, t, NULL) < 0 ||
	    !big_read(x->v, PARTS, t, (size_t)e->c->size))
		return -1;
	forced_memzero(t, sizeof(t));
	return 0;
}

/* NULL if it isn't on the curve */
struct crypto_ec_point *
crypto_ec_point_from_bin(struct crypto_ec *e, const u8 *val)
{
	struct crypto_ec_point *p = crypto_ec_point_init(e);

	if (p && !nist_read(e->c, &p->p, val, val + e->c->size)) {
		os_free(p);
		p = NULL;
	}
	return p;
}

int
crypto_ec_point_add(struct crypto_ec *e, const struct crypto_ec_point *a,
    const struct crypto_ec_point *b, struct crypto_ec_point *c)
{
	struct nist_point r;

	nist_add(e->c, &r, &a->p, &b->p);
	c->p = r;
	return 0;
}

int
crypto_ec_point_mul(struct crypto_ec *e, const struct crypto_ec_point *p,
    const struct crypto_bignum *b, struct crypto_ec_point *res)
{
	struct crypto_bignum t;
	struct nist_point r;
	u8 times[NIST_MOST];

	if (crypto_bignum_mod(b, &e->order, &t) < 0 ||
	    !big_write(t.v, PARTS, times, (size_t)e->c->size))
		return -1;
	nist_mul(e->c, &r, &p->p, times);
	res->p = r;
	forced_memzero(&t, sizeof(t));
	forced_memzero(times, sizeof(times));
	return 0;
}

int
crypto_ec_point_invert(struct crypto_ec *e, struct crypto_ec_point *p)
{
	struct nist_point r;

	nist_minus(e->c, &r, &p->p);
	p->p = r;
	return 0;
}

struct crypto_bignum *
crypto_ec_point_compute_y_sqr(struct crypto_ec *e, const struct crypto_bignum *x)
{
	struct crypto_bignum *r = crypto_bignum_init();

	/* (x^2 + a) x + b */
	if (r && (crypto_bignum_sqrmod(x, &e->prime, r) < 0 ||
	    crypto_bignum_addmod(r, &e->a, &e->prime, r) < 0 ||
	    crypto_bignum_mulmod(r, x, &e->prime, r) < 0 ||
	    crypto_bignum_addmod(r, &e->b, &e->prime, r) < 0)) {
		crypto_bignum_deinit(r, 1);
		r = NULL;
	}
	return r;
}

int
crypto_ec_point_is_at_infinity(struct crypto_ec *e, const struct crypto_ec_point *p)
{
	return nist_nowhere(e->c, &p->p);
}

int
crypto_ec_point_is_on_curve(struct crypto_ec *e, const struct crypto_ec_point *p)
{
	u8 x[NIST_MOST], y[NIST_MOST];
	struct nist_point t;

	return nist_nowhere(e->c, &p->p) ||
	    (crypto_ec_point_to_bin(e, p, x, y) == 0 && nist_read(e->c, &t, x, y));
}

int
crypto_ec_point_cmp(const struct crypto_ec *e, const struct crypto_ec_point *a,
    const struct crypto_ec_point *b)
{
	u8 ax[NIST_MOST], ay[NIST_MOST], bx[NIST_MOST], by[NIST_MOST];
	bool a_there = nist_write(e->c, &a->p, ax, ay),
	    b_there = nist_write(e->c, &b->p, bx, by);

	if (!a_there || !b_there)
		return a_there != b_there;
	return os_memcmp_const(ax, bx, (size_t)e->c->size) != 0 ||
	    os_memcmp_const(ay, by, (size_t)e->c->size) != 0;
}

void
crypto_ec_point_debug_print(const struct crypto_ec *e, const struct crypto_ec_point *p,
    const char *title)
{
	u8 x[NIST_MOST], y[NIST_MOST];

	if (!nist_write(e->c, &p->p, x, y)) {
		wpa_printf(MSG_DEBUG, "%s: nowhere", title);
		return;
	}
	wpa_hexdump(MSG_DEBUG, title, x, (size_t)e->c->size);
	wpa_hexdump(MSG_DEBUG, title, y, (size_t)e->c->size);
}
