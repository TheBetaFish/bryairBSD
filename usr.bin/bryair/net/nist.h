/* SPDX-License-Identifier: 0BSD */
/* The curves P-256, P-384 and P-521 of SP 800-186, for what public.c hasn't:
 * signing, and calculating with points. All of it takes the same time whatever
 * the secrets are. */
#ifndef NIST_H
#define NIST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "big.h"

enum { NIST_PARTS = 9, NIST_MOST = 66 };	/* of a number: parts, and bytes */

struct nist {
	int bits, size;			/* size is in bytes */
	struct modulus p, q;		/* of the coordinates, and how many points */
	uint64_t b[NIST_PARTS];		/* y^2 = x^3 - 3x + b; inside p */
	uint64_t x[NIST_PARTS], y[NIST_PARTS];
};

/* The coordinates are x/z and y/z. */
struct nist_point {
	uint64_t x[NIST_PARTS], y[NIST_PARTS], z[NIST_PARTS];
};

const struct nist *nist_get(int bits);		/* 256, 384 or 521, else NULL */

/* These have c->size bytes each. Reading is false if that isn't on the curve, and
 * writing if the point is the one that's nowhere. */
bool nist_read(const struct nist *c, struct nist_point *p, const uint8_t *x,
    const uint8_t *y);
bool nist_write(const struct nist *c, const struct nist_point *p, uint8_t *x,
    uint8_t *y);
void nist_base(const struct nist *c, struct nist_point *p);
void nist_add(const struct nist *c, struct nist_point *r,
    const struct nist_point *a, const struct nist_point *b);
void nist_minus(const struct nist *c, struct nist_point *r,
    const struct nist_point *a);
void nist_none(const struct nist *c, struct nist_point *p);	/* nowhere */
bool nist_nowhere(const struct nist *c, const struct nist_point *p);
/* How often is c->size bytes. */
void nist_mul(const struct nist *c, struct nist_point *r,
    const struct nist_point *p, const uint8_t *times);

/* ---- Keys: a secret number, and the point that goes with it ---- */

bool nist_secret_fits(const struct nist *c, const uint8_t *secret);
void nist_new_secret(const struct nist *c, uint8_t *secret);
bool nist_public(const struct nist *c, const uint8_t *secret, uint8_t *x, uint8_t *y);
/* What both sides get from their own secret and the other's point, x only */
bool nist_shared(const struct nist *c, const uint8_t *secret, const uint8_t *x,
    const uint8_t *y, uint8_t *out);
/* The digest is made with the hash of hash_start() that has this size. */
bool nist_sign(const struct nist *c, const uint8_t *secret, int hash,
    const uint8_t *digest, uint8_t *r, uint8_t *s);
bool nist_fits(const struct nist *c, const uint8_t *x, const uint8_t *y,
    const uint8_t *digest, size_t n, const uint8_t *r, const uint8_t *s);

#endif
