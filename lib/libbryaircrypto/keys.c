/* SPDX-License-Identifier: 0BSD */
/* RSA, curves, and agreeing on a secret */
#include <string.h>

#include "own.h"

/* ---- RSA ---- */

RSA *
RSA_new(void)
{
	RSA *r = calloc(1, sizeof(*r));

	if (r)
		r->used = 1;
	return r;
}

void
RSA_free(RSA *r)
{
	if (!r || --r->used > 0)
		return;
	BN_clear_free(r->n);
	BN_clear_free(r->e);
	BN_clear_free(r->d);
	BN_clear_free(r->p);
	BN_clear_free(r->q);
	BN_clear_free(r->dmp1);
	BN_clear_free(r->dmq1);
	BN_clear_free(r->iqmp);
	free(r);
}

RSA *
RSAPublicKey_dup(const RSA *r)
{
	RSA *to = RSA_new();

	if (to && (!(to->n = BN_dup(r->n)) || !(to->e = BN_dup(r->e)))) {
		RSA_free(to);
		to = NULL;
	}
	return to;
}

int
RSA_bits(const RSA *r)
{
	return r->n ? BN_num_bits(r->n) : 0;
}

int
RSA_blinding_on(RSA *r, BN_CTX *c)
{
	(void)r;		/* The time never depends on what's calculated. */
	(void)c;
	return 1;
}

static void
take(BIGNUM **to, BIGNUM *a)
{
	if (a && a != *to) {
		BN_clear_free(*to);
		*to = a;
	}
}

int
RSA_set0_key(RSA *r, BIGNUM *n, BIGNUM *e, BIGNUM *d)
{
	if ((!r->n && !n) || (!r->e && !e))
		return 0;
	take(&r->n, n);
	take(&r->e, e);
	take(&r->d, d);
	return 1;
}

int
RSA_set0_factors(RSA *r, BIGNUM *p, BIGNUM *q)
{
	if ((!r->p && !p) || (!r->q && !q))
		return 0;
	take(&r->p, p);
	take(&r->q, q);
	return 1;
}

int
RSA_set0_crt_params(RSA *r, BIGNUM *dmp1, BIGNUM *dmq1, BIGNUM *iqmp)
{
	if ((!r->dmp1 && !dmp1) || (!r->dmq1 && !dmq1) || (!r->iqmp && !iqmp))
		return 0;
	take(&r->dmp1, dmp1);
	take(&r->dmq1, dmq1);
	take(&r->iqmp, iqmp);
	return 1;
}

static void
give(const BIGNUM **to, const BIGNUM *a)
{
	if (to)
		*to = a;
}

void
RSA_get0_key(const RSA *r, const BIGNUM **n, const BIGNUM **e, const BIGNUM **d)
{
	give(n, r->n);
	give(e, r->e);
	give(d, r->d);
}

void
RSA_get0_factors(const RSA *r, const BIGNUM **p, const BIGNUM **q)
{
	give(p, r->p);
	give(q, r->q);
}

void
RSA_get0_crt_params(const RSA *r, const BIGNUM **dmp1, const BIGNUM **dmq1,
    const BIGNUM **iqmp)
{
	give(dmp1, r->dmp1);
	give(dmq1, r->dmq1);
	give(iqmp, r->iqmp);
}

/* ---- Diffie and Hellman's way ---- */

struct dh_key {
	BIGNUM *p, *q, *g, *open, *secret;
	int bits;
};

DH *
DH_new(void)
{
	return calloc(1, sizeof(DH));
}

void
DH_free(DH *d)
{
	if (!d)
		return;
	BN_clear_free(d->p);
	BN_clear_free(d->q);
	BN_clear_free(d->g);
	BN_clear_free(d->open);
	BN_clear_free(d->secret);
	free(d);
}

int
DH_set0_pqg(DH *d, BIGNUM *p, BIGNUM *q, BIGNUM *g)
{
	if ((!d->p && !p) || (!d->g && !g))
		return 0;
	take(&d->p, p);
	take(&d->q, q);
	take(&d->g, g);
	return 1;
}

void
DH_get0_pqg(const DH *d, const BIGNUM **p, const BIGNUM **q, const BIGNUM **g)
{
	give(p, d->p);
	give(q, d->q);
	give(g, d->g);
}

void
DH_get0_key(const DH *d, const BIGNUM **open, const BIGNUM **secret)
{
	give(open, d->open);
	give(secret, d->secret);
}

int
DH_set_length(DH *d, long bits)
{
	if (bits < 1 || bits > BIG_MOST * 64)
		return 0;
	d->bits = (int)bits;
	return 1;
}

int
DH_size(const DH *d)
{
	return BN_num_bytes(d->p);
}

/* out = a^secret mod p, with all of its bytes */
static bool
power(const DH *d, const BIGNUM *a, uint8_t *out)
{
	uint8_t p[RSA_MOST], in[RSA_MOST], e[RSA_MOST];
	size_t size = (size_t)DH_size(d),
	    e_n = d->bits ? (size_t)(d->bits + 7) / 8 : size;
	bool fine;

	fine = !a->minus && BN_cmp(a, d->p) < 0 && bn_bytes(d->p, p, size) &&
	    bn_bytes(a, in, size) && bn_bytes(d->secret, e, e_n) &&
	    mod_power_bytes(p, size, in, size, e, e_n, out);
	wipe(e, sizeof(e));
	return fine;
}

int
DH_generate_key(DH *d)
{
	uint8_t out[RSA_MOST];
	int most = d->p ? BN_num_bits(d->p) - 1 : 0;

	if (!d->g || most < 2)
		return wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
	if (d->bits == 0 || d->bits > most)
		d->bits = most;
	if (!d->secret && !(d->secret = BN_new()))
		return 0;
	if (!d->open && !(d->open = BN_new()))
		return 0;
	return BN_rand(d->secret, d->bits, 0, 0) && power(d, d->g, out) &&
	    BN_bin2bn(out, DH_size(d), d->open) ? 1 :
	    wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
}

/* 1 and p - 1 would make a secret that everyone knows. */
int
DH_compute_key(unsigned char *out, const BIGNUM *theirs, DH *d)
{
	BIGNUM last;
	int size;

	if (!d->p || !d->secret || !BN_sub(&last, d->p, BN_value_one()) ||
	    BN_cmp(theirs, BN_value_one()) <= 0 || BN_cmp(theirs, &last) >= 0 ||
	    !power(d, theirs, out)) {
		wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
		return -1;
	}
	size = DH_size(d);
	return size;
}

/* ---- Curves ---- */

static const struct {
	int nid, bits;
	uint8_t name[8], name_n;
} curves[] = {
	{ NID_X9_62_prime256v1, 256, { 0x2a, 0x86, 0x48, 0xce, 0x3d, 3, 1, 7 }, 8 },
	{ NID_secp384r1, 384, { 0x2b, 0x81, 4, 0, 34 }, 5 },
	{ NID_secp521r1, 521, { 0x2b, 0x81, 4, 0, 35 }, 5 },
};

static bool
set_group(struct ec_group *g, int nid)
{
	for (int i = 0; i < 3; i++)
		if (curves[i].nid == nid) {
			g->nid = nid;
			g->c = nist_get(curves[i].bits);
			return true;
		}
	return wrong(ERR_LIB_EVP, EVP_R_UNSUPPORTED);
}

bool
curve_name(struct der name, struct ec_group *g)
{
	for (int i = 0; i < 3; i++)
		if (name.n == curves[i].name_n && !memcmp(name.p, curves[i].name,
		    name.n))
			return set_group(g, curves[i].nid);
	return wrong(ERR_LIB_EVP, EVP_R_UNSUPPORTED);
}

void
write_curve_name(struct writer *w, const struct ec_group *g)
{
	size_t end = w->at;

	for (int i = 0; i < 3; i++)
		if (curves[i].nid == g->nid)
			write_bytes(w, curves[i].name, curves[i].name_n);
	write_head(w, DER_NAME, end);
}

EC_GROUP *
EC_GROUP_new_by_curve_name(int nid)
{
	struct ec_group g, *to;

	if (!set_group(&g, nid) || !(to = malloc(sizeof(*to))))
		return NULL;
	*to = g;
	return to;
}

void
EC_GROUP_free(EC_GROUP *g)
{
	free(g);
}

/* 0 if they are the same */
int
EC_GROUP_cmp(const EC_GROUP *a, const EC_GROUP *b, BN_CTX *c)
{
	(void)c;
	return a->nid != b->nid;
}

int
EC_GROUP_get_curve_name(const EC_GROUP *g)
{
	return g->nid;
}

int
EC_GROUP_get_degree(const EC_GROUP *g)
{
	return g->c->bits;
}

int
EC_GROUP_get_order(const EC_GROUP *g, BIGNUM *r, BN_CTX *c)
{
	(void)c;
	memset(r, 0, sizeof(*r));
	memcpy(r->v, g->c->q.m, (size_t)g->c->q.n * 8);
	return 1;
}

int
EC_GROUP_get_cofactor(const EC_GROUP *g, BIGNUM *r, BN_CTX *c)
{
	(void)g;
	(void)c;
	return BN_set_word(r, 1);
}

void
EC_GROUP_set_asn1_flag(EC_GROUP *g, int flag)
{
	(void)g;		/* They're always written with their names. */
	(void)flag;
}

EC_GROUP *
d2i_ECPKParameters(EC_GROUP **to, const unsigned char **p, long n)
{
	struct der in = { *p, n > 0 ? (size_t)n : 0 }, name;
	struct ec_group g;

	if (!der_get(&in, DER_NAME, &name) || !curve_name(name, &g))
		return NULL;
	*p = in.p;
	if (to)
		EC_GROUP_free(*to);
	return to ? (*to = EC_GROUP_new_by_curve_name(g.nid)) :
	    EC_GROUP_new_by_curve_name(g.nid);
}

EC_POINT *
EC_POINT_new(const EC_GROUP *g)
{
	EC_POINT *p = calloc(1, sizeof(*p));

	if (p && g && g->c) {
		p->c = g->c;
		nist_none(g->c, &p->p);
	}
	return p;
}

void
EC_POINT_clear_free(EC_POINT *p)
{
	if (p)
		wipe(p, sizeof(*p));
	free(p);
}

void
EC_POINT_free(EC_POINT *p)
{
	EC_POINT_clear_free(p);
}

int
EC_POINT_is_at_infinity(const EC_GROUP *g, const EC_POINT *p)
{
	return nist_nowhere(g->c, &p->p);
}

int
EC_POINT_get_affine_coordinates(const EC_GROUP *g, const EC_POINT *p, BIGNUM *x,
    BIGNUM *y, BN_CTX *c)
{
	uint8_t a[NIST_MOST], b[NIST_MOST];

	(void)c;
	if (p->c != g->c || !nist_write(g->c, &p->p, a, b))
		return wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
	return (!x || BN_bin2bn(a, g->c->size, x)) &&
	    (!y || BN_bin2bn(b, g->c->size, y));
}

static int
set_point(const EC_GROUP *g, EC_POINT *p, const uint8_t *x, const uint8_t *y)
{
	struct nist_point t;

	if (!nist_read(g->c, &t, x, y))
		return wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
	p->c = g->c;
	p->p = t;
	return 1;
}

int
EC_POINT_set_affine_coordinates(const EC_GROUP *g, EC_POINT *p, const BIGNUM *x,
    const BIGNUM *y, BN_CTX *c)
{
	uint8_t a[NIST_MOST], b[NIST_MOST];
	size_t size = (size_t)g->c->size;

	(void)c;
	return bn_bytes(x, a, size) && bn_bytes(y, b, size) ? set_point(g, p, a, b) :
	    wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
}

int
EC_POINT_is_on_curve(const EC_GROUP *g, const EC_POINT *p, BN_CTX *c)
{
	uint8_t a[NIST_MOST], b[NIST_MOST];
	struct nist_point t;

	(void)c;
	return p->c == g->c && (nist_nowhere(g->c, &p->p) ||
	    (nist_write(g->c, &p->p, a, b) && nist_read(g->c, &t, a, b)));
}

/* Only the long form is there: nothing that's in use sends the short one. */
int
EC_POINT_oct2point(const EC_GROUP *g, EC_POINT *p, const unsigned char *from, size_t n,
    BN_CTX *c)
{
	size_t size = (size_t)g->c->size;

	(void)c;
	if (n != size * 2 + 1 || from[0] != POINT_CONVERSION_UNCOMPRESSED)
		return wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
	return set_point(g, p, from + 1, from + 1 + size);
}

size_t
EC_POINT_point2oct(const EC_GROUP *g, const EC_POINT *p, point_conversion_form_t form,
    unsigned char *to, size_t n, BN_CTX *c)
{
	size_t size = (size_t)g->c->size, all = size * 2 + 1;

	(void)c;
	if (p->c != g->c || nist_nowhere(g->c, &p->p) ||
	    form != POINT_CONVERSION_UNCOMPRESSED || (to && n < all))
		return (size_t)wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
	if (to) {
		to[0] = POINT_CONVERSION_UNCOMPRESSED;
		nist_write(g->c, &p->p, to + 1, to + 1 + size);
	}
	return all;
}

/* r = n times the base + m times q */
int
EC_POINT_mul(const EC_GROUP *g, EC_POINT *r, const BIGNUM *n, const EC_POINT *q,
    const BIGNUM *m, BN_CTX *c)
{
	uint8_t times[NIST_MOST];
	struct nist_point sum, more;
	size_t size = (size_t)g->c->size;
	bool any = false;

	(void)c;
	if (n) {
		if (!bn_bytes(n, times, size))
			return wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
		nist_base(g->c, &sum);
		nist_mul(g->c, &sum, &sum, times);
		any = true;
	}
	if (q && m) {
		if (q->c != g->c || !bn_bytes(m, times, size))
			return wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
		nist_mul(g->c, &more, &q->p, times);
		if (any)
			nist_add(g->c, &sum, &sum, &more);
		else
			sum = more;
		any = true;
	}
	wipe(times, sizeof(times));
	if (!any)
		return wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
	r->c = g->c;
	r->p = sum;
	return 1;
}

/* ---- Keys with curves ---- */

EC_KEY *
EC_KEY_new(void)
{
	EC_KEY *k = calloc(1, sizeof(*k));

	if (k)
		k->used = 1;
	return k;
}

void
EC_KEY_free(EC_KEY *k)
{
	if (!k || --k->used > 0)
		return;
	BN_clear_free(k->secret);
	EC_POINT_free(k->open);
	free(k);
}

EC_KEY *
EC_KEY_new_by_curve_name(int nid)
{
	EC_KEY *k = EC_KEY_new();

	if (k && !set_group(&k->group, nid)) {
		EC_KEY_free(k);
		k = NULL;
	}
	return k;
}

EC_KEY *
EC_KEY_dup(const EC_KEY *k)
{
	EC_KEY *to = EC_KEY_new();

	if (!to)
		return NULL;
	to->group = k->group;
	if ((k->secret && !EC_KEY_set_private_key(to, k->secret)) ||
	    (k->open && !EC_KEY_set_public_key(to, k->open))) {
		EC_KEY_free(to);
		to = NULL;
	}
	return to;
}

const EC_GROUP *
EC_KEY_get0_group(const EC_KEY *k)
{
	return k->group.c ? &k->group : NULL;
}

int
EC_KEY_set_group(EC_KEY *k, const EC_GROUP *g)
{
	k->group = *g;
	return 1;
}

const BIGNUM *
EC_KEY_get0_private_key(const EC_KEY *k)
{
	return k->secret;
}

const EC_POINT *
EC_KEY_get0_public_key(const EC_KEY *k)
{
	return k->open;
}

int
EC_KEY_set_private_key(EC_KEY *k, const BIGNUM *d)
{
	uint8_t secret[NIST_MOST];
	BIGNUM *t;
	bool fits;

	fits = k->group.c && bn_bytes(d, secret, (size_t)k->group.c->size) &&
	    nist_secret_fits(k->group.c, secret);
	wipe(secret, sizeof(secret));
	if (!fits || !(t = BN_dup(d)))
		return wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
	take(&k->secret, t);
	return 1;
}

int
EC_KEY_set_public_key(EC_KEY *k, const EC_POINT *p)
{
	EC_POINT *t;

	if (!k->group.c || p->c != k->group.c || !(t = malloc(sizeof(*t))))
		return wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
	*t = *p;
	EC_POINT_free(k->open);
	k->open = t;
	return 1;
}

int
EC_KEY_generate_key(EC_KEY *k)
{
	uint8_t secret[NIST_MOST];
	EC_POINT p;
	int fine;

	if (!k->group.c)
		return wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
	nist_new_secret(k->group.c, secret);
	p.c = k->group.c;
	nist_base(p.c, &p.p);
	nist_mul(p.c, &p.p, &p.p, secret);
	if (!k->secret)
		k->secret = BN_new();
	fine = k->secret && BN_bin2bn(secret, p.c->size, k->secret) &&
	    EC_KEY_set_public_key(k, &p);
	wipe(secret, sizeof(secret));
	return fine;
}

EC_KEY *
o2i_ECPublicKey(EC_KEY **k, const unsigned char **p, long n)
{
	EC_POINT t;

	/* The curve has to be known already. */
	if (!k || !*k || !(*k)->group.c || n < 0 ||
	    !EC_POINT_oct2point(&(*k)->group, &t, *p, (size_t)n, NULL) ||
	    !EC_KEY_set_public_key(*k, &t))
		return NULL;
	*p += n;
	return *k;
}

/* Returns how many bytes it gave, or -1. */
int
ECDH_compute_key(void *out, size_t n, const EC_POINT *theirs, const EC_KEY *k,
    void *(*kdf)(const void *in, size_t in_n, void *out, size_t *out_n))
{
	const struct nist *c = k->group.c;
	uint8_t secret[NIST_MOST], x[NIST_MOST], y[NIST_MOST], got[NIST_MOST];
	size_t size;
	int r = -1;

	if (!c || !k->secret || theirs->c != c || kdf)
		return wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE) - 1;
	size = (size_t)c->size;
	if (bn_bytes(k->secret, secret, size) && nist_write(c, &theirs->p, x, y) &&
	    nist_shared(c, secret, x, y, got)) {
		r = (int)(n < size ? n : size);
		memcpy(out, got, (size_t)r);
	} else {
		wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
	}
	wipe(secret, sizeof(secret));
	wipe(got, sizeof(got));
	return r;
}

/* ---- Their signatures ---- */

ECDSA_SIG *
ECDSA_SIG_new(void)
{
	return calloc(1, sizeof(ECDSA_SIG));
}

void
ECDSA_SIG_free(ECDSA_SIG *s)
{
	if (s) {
		BN_free(s->r);
		BN_free(s->s);
	}
	free(s);
}

void
ECDSA_SIG_get0(const ECDSA_SIG *s, const BIGNUM **r, const BIGNUM **t)
{
	give(r, s->r);
	give(t, s->s);
}

int
ECDSA_SIG_set0(ECDSA_SIG *s, BIGNUM *r, BIGNUM *t)
{
	if (!r || !t)
		return 0;
	take(&s->r, r);
	take(&s->s, t);
	return 1;
}

ECDSA_SIG *
d2i_ECDSA_SIG(ECDSA_SIG **to, const unsigned char **p, long n)
{
	struct der in = { *p, n > 0 ? (size_t)n : 0 }, list;
	ECDSA_SIG *s = ECDSA_SIG_new();

	if (!s || !der_get(&in, DER_LIST, &list) || !(s->r = der_number(&list)) ||
	    !(s->s = der_number(&list)) || list.n > 0) {
		wrong(ERR_LIB_ASN1, EVP_R_DECODE_ERROR);
		ECDSA_SIG_free(s);
		return NULL;
	}
	*p = in.p;
	if (to) {
		ECDSA_SIG_free(*to);
		*to = s;
	}
	return s;
}

/* p is set to after it, or gets new memory if it's there but NULL. */
int
i2d_ECDSA_SIG(const ECDSA_SIG *s, unsigned char **p)
{
	struct writer w;
	size_t n;

	if (!write_start(&w, 200))
		return -1;
	write_number(&w, s->s);
	write_number(&w, s->r);
	write_head(&w, DER_LIST, w.room);
	n = w.room - w.at;
	if (w.full) {
		write_end(&w);
		return -1;
	}
	if (p && *p) {
		memcpy(*p, w.p + w.at, n);
		*p += n;
	} else if (p && (*p = malloc(n))) {
		memcpy(*p, w.p + w.at, n);
	}
	write_end(&w);
	return (int)n;
}
