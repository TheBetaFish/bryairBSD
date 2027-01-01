/* SPDX-License-Identifier: 0BSD */
/* RSA keys of their owner, from RFC 8017 and FIPS 186-5 */
#include <stdlib.h>
#include <string.h>

#include "crypto.h"
#include "rsa.h"

enum { LIMBS = BIG_MOST };

bool
rsa_set(struct rsa_number *to, const uint8_t *p, size_t n)
{
	while (n && !*p) {
		p++;
		n--;
	}
	if (to->p)
		wipe(to->p, to->n);
	free(to->p);
	to->n = 0;
	if (!(to->p = malloc(n + 1)))
		return false;
	memcpy(to->p, p, n);
	to->n = n;
	return true;
}

static bool
set_big(struct rsa_number *to, const uint64_t *a, int n)
{
	uint8_t t[RSA_MOST];
	bool fine;

	big_write(a, n, t, (size_t)n * 8);
	fine = rsa_set(to, t, (size_t)n * 8);
	wipe(t, sizeof(t));
	return fine;
}

void
rsa_clear(struct rsa *k)
{
	struct rsa_number *all[] = { &k->n, &k->e, &k->d, &k->p, &k->q, &k->part };

	for (int i = 0; i < 6; i++) {
		if (all[i]->p)
			wipe(all[i]->p, all[i]->n);
		free(all[i]->p);
	}
	memset(k, 0, sizeof(*k));
}

int
rsa_bits(const struct rsa *k)
{
	return !k->n.n ? 0 : (int)k->n.n * 8 - __builtin_clz(k->n.p[0]) + 24;
}

static int
limbs(size_t bytes)
{
	return (int)((bytes + 7) / 8);
}

static bool
power(const struct rsa_number *m, const struct rsa_number *e, const uint8_t *in,
    size_t in_n, uint8_t *out)
{
	return mod_power_bytes(m->p, m->n, in, in_n, e->p, e->n, out);
}

bool
rsa_public(const struct rsa *k, const uint8_t *in, uint8_t *out)
{
	return power(&k->n, &k->e, in, k->n.n, out) && memcmp(in, k->n.p, k->n.n) < 0;
}

/* in^d mod m, where m is p or q, by way of d mod (m - 1) */
static bool
half(const struct rsa *k, const struct rsa_number *m, const uint8_t *in, int n,
    uint64_t *out)
{
	uint64_t less[LIMBS], e[LIMBS];
	uint8_t t[RSA_MOST], e_bytes[RSA_MOST];
	struct rsa_number e_number = { e_bytes, (size_t)n * 8 };
	bool fine;

	fine = big_read(less, n, m->p, m->n) && big_read(e, LIMBS, k->d.p, k->d.n);
	if (!fine || !(less[0] & 1))
		return false;
	less[0]--;
	big_rest(e, e, limbs(k->d.n), less, n);
	big_write(e, n, e_bytes, (size_t)n * 8);
	fine = power(m, &e_number, in, k->n.n, t) && big_read(out, n, t, m->n);
	wipe(t, sizeof(t));
	wipe(e, sizeof(e));
	wipe(e_bytes, sizeof(e_bytes));
	return fine;
}

/* With p and q separately, which is much faster. It gives nothing away unless
 * it's right: a wrong one would show p or q to others. */
bool
rsa_secret(const struct rsa *k, const uint8_t *in, uint8_t *out)
{
	struct modulus m;
	uint64_t a[LIMBS], b[LIMBS], part[LIMBS], h[LIMBS], q[LIMBS], p[LIMBS],
	    sum[LIMBS * 2];
	uint8_t check[RSA_MOST];
	size_t size = k->n.n;
	int n = limbs(k->p.n > k->q.n ? k->p.n : k->q.n);
	bool fine = false;

	if (!size || size > RSA_MOST || memcmp(in, k->n.p, size) >= 0)
		return false;
	if (!k->p.n || !k->q.n || !k->part.n || n * 2 > LIMBS) {
		if (!k->d.n || !power(&k->n, &k->d, in, size, out))
			return false;
	} else {
		if (!big_read(p, n, k->p.p, k->p.n) || !big_read(q, n, k->q.p, k->q.n) ||
		    !half(k, &k->p, in, n, a) || !half(k, &k->q, in, n, b) ||
		    !big_read(part, n, k->part.p, k->part.n) || !mod_start(&m, p, n))
			goto end;
		/* out = b + q * ((a - b) * part mod p) */
		memset(h, 0, sizeof(h));
		big_rest(h, b, n, m.m, m.n);
		mod_sub(&m, h, a, h);
		mod_in(&m, h, h);
		big_rest(part, part, n, m.m, m.n);
		mod_mul(&m, h, h, part);
		memset(sum, 0, sizeof(sum));
		big_mul(sum, q, h, n);
		memset(b + n, 0, (size_t)n * 8);
		big_add(sum, sum, b, n * 2);
		if (!big_write(sum, n * 2, out, size))
			goto end;
	}
	fine = rsa_public(k, out, check) && !memcmp(check, in, size);
end:
	if (!fine)
		wipe(out, size);
	wipe(&m, sizeof(m));
	wipe(a, sizeof(a));
	wipe(b, sizeof(b));
	wipe(h, sizeof(h));
	wipe(part, sizeof(part));
	wipe(p, sizeof(p));
	wipe(q, sizeof(q));
	wipe(sum, sizeof(sum));
	return fine;
}

/* 1/q mod p, as q^(p - 2) */
static bool
set_part(struct rsa *k)
{
	uint64_t e[LIMBS], two[LIMBS] = { 2 };
	uint8_t bytes[RSA_MOST], out[RSA_MOST];
	struct rsa_number e_number = { bytes, k->p.n };
	int n = limbs(k->p.n);
	bool fine;

	if (!k->p.n || k->p.n > RSA_MOST || !big_read(e, n, k->p.p, k->p.n) ||
	    big_sub(e, e, two, n))
		return false;
	big_write(e, n, bytes, k->p.n);
	fine = power(&k->p, &e_number, k->q.p, k->q.n, out) &&
	    rsa_set(&k->part, out, k->p.n);
	wipe(e, sizeof(e));
	wipe(bytes, sizeof(bytes));
	wipe(out, sizeof(out));
	return fine;
}

bool
rsa_complete(struct rsa *k)
{
	uint64_t p[LIMBS], q[LIMBS], n[LIMBS], product[LIMBS * 2];
	uint8_t in[RSA_MOST], out[RSA_MOST];
	int size = limbs(k->p.n > k->q.n ? k->p.n : k->q.n);
	bool fine;

	if (!k->n.n || k->n.n > RSA_MOST || !k->e.n || !size || size * 2 > LIMBS ||
	    !(k->n.p[k->n.n - 1] & 1) || !(k->e.p[k->e.n - 1] & 1) ||
	    (k->e.n == 1 && k->e.p[0] == 1))
		return false;
	fine = big_read(p, size, k->p.p, k->p.n) && big_read(q, size, k->q.p, k->q.n) &&
	    big_read(n, size * 2, k->n.p, k->n.n);
	big_mul(product, p, q, size);
	fine = fine && big_same(product, n, size * 2) && set_part(k);
	wipe(p, sizeof(p));
	wipe(q, sizeof(q));
	wipe(product, sizeof(product));
	random_bytes(in, k->n.n);
	in[0] = 0;
	return fine && rsa_secret(k, in, out);
}

/* d = (1 + up * l) / e, where l is a multiple of p - 1 and q - 1, and up is what
 * makes that divisible */
bool
rsa_make(struct rsa *k, int bits)
{
	static const uint32_t e = 65537;
	uint64_t p[LIMBS], q[LIMBS], a[LIMBS], b[LIMBS], n[LIMBS], l[LIMBS], t[LIMBS],
	    one[LIMBS] = { 1 }, rest, up;
	int i, half_n = bits / 128, all = half_n * 2;
	bool fine;

	rsa_clear(k);
	if (bits < 1024 || bits % 128 || all > LIMBS - 1)
		return false;
	do {
		big_prime(p, bits / 2);
	} while (big_small_rest(p, half_n, e) == 1);
	do {
		big_prime(q, bits / 2);
		/* Two that are close to each other could be guessed from n. */
		if (big_less(p, q, half_n))
			big_sub(a, q, p, half_n);
		else
			big_sub(a, p, q, half_n);
	} while (big_small_rest(q, half_n, e) == 1 ||
	    big_bits(a, half_n) <= bits / 2 - 100);
	big_mul(n, p, q, half_n);
	memcpy(a, p, (size_t)half_n * 8);
	memcpy(b, q, (size_t)half_n * 8);
	a[0]--;
	b[0]--;
	big_mul(l, a, b, half_n);
	/* Both are even, so half of it is a multiple of both, too. */
	for (i = 0; i < all; i++)
		l[i] = l[i] >> 1 | (i + 1 < all ? l[i + 1] << 63 : 0);
	rest = big_small_rest(l, all, e);
	for (up = 1; (1 + up * rest) % e; up++)
		;
	l[all] = 0;
	memset(t, 0, sizeof(t));
	for (i = 0, rest = 0; i <= all; i++) {
		unsigned __int128 w = (unsigned __int128)l[i] * up + rest;

		t[i] = (uint64_t)w;
		rest = (uint64_t)(w >> 64);
	}
	big_add(t, t, one, all + 1);
	fine = !big_small_divide(t, all + 1, e);
	fine = fine && set_big(&k->n, n, all) && set_big(&k->d, t, all + 1) &&
	    set_big(&k->p, p, half_n) && set_big(&k->q, q, half_n) &&
	    rsa_set(&k->e, (const uint8_t []){ 1, 0, 1 }, 3) && rsa_complete(k);
	wipe(p, sizeof(p));
	wipe(q, sizeof(q));
	wipe(a, sizeof(a));
	wipe(b, sizeof(b));
	wipe(l, sizeof(l));
	wipe(t, sizeof(t));
	if (!fine)
		rsa_clear(k);
	return fine;
}

/* ---- Signatures ---- */

/* What's signed: 0 1 255 ... 255 0, which hash it is, and the digest */
static bool
fill(uint8_t *to, size_t n, int hash, const uint8_t *digest)
{
	static const uint8_t sha1[] = { 0x30, 0x21, 0x30, 9, 6, 5, 0x2b, 0x0e, 3, 2,
	    0x1a, 5, 0, 4, 20 };
	uint8_t sha2[] = { 0x30, (uint8_t)(17 + hash), 0x30, 13, 6, 9, 0x60, 0x86, 0x48,
	    1, 0x65, 3, 4, 2, (uint8_t)(hash == 32 ? 1 : hash == 48 ? 2 : 3), 5, 0, 4,
	    (uint8_t)hash };
	const uint8_t *name = hash == RSA_SHA1 ? sha1 : sha2;
	size_t name_n = hash == RSA_MD5_SHA1 ? 0 :
	    hash == RSA_SHA1 ? sizeof(sha1) : sizeof(sha2), rest;

	if (hash != RSA_SHA1 && hash != RSA_MD5_SHA1 && hash != SHA256 &&
	    hash != SHA384 && hash != SHA512)
		return false;
	rest = name_n + (size_t)hash;
	if (n < rest + 11)
		return false;
	memset(to, 0xff, n);
	to[0] = 0;
	to[1] = 1;
	to[n - rest - 1] = 0;
	memcpy(to + n - rest, name, name_n);
	memcpy(to + n - (size_t)hash, digest, (size_t)hash);
	return true;
}

bool
rsa_sign(const struct rsa *k, int hash, const uint8_t *digest, uint8_t *sig)
{
	uint8_t text[RSA_MOST];

	return k->n.n <= RSA_MOST && fill(text, k->n.n, hash, digest) &&
	    rsa_secret(k, text, sig);
}

bool
rsa_fits(const struct rsa *k, int hash, const uint8_t *digest, const uint8_t *sig,
    size_t n)
{
	uint8_t want[RSA_MOST], got[RSA_MOST];

	return n == k->n.n && n && n <= RSA_MOST && fill(want, n, hash, digest) &&
	    rsa_public(k, sig, got) && !memcmp(want, got, n);
}
