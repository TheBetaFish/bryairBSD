/* SPDX-License-Identifier: 0BSD */
/* RSA keys of their owner: making them, and signing. RFC 8017 */
#ifndef RSA_H
#define RSA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "big.h"

enum { RSA_MOST = BIG_MOST * 8 };	/* bytes of n */

/* The numbers of a key, each as bytes from the highest on, without zeros in
 * front. part is 1/q mod p. Without secrets only n and e are there. */
struct rsa_number {
	uint8_t *p;
	size_t n;
};
struct rsa {
	struct rsa_number n, e, d, p, q, part;
};

/* The copy doesn't have zeros in front. */
bool rsa_set(struct rsa_number *to, const uint8_t *p, size_t n);
void rsa_clear(struct rsa *k);
int rsa_bits(const struct rsa *k);

bool rsa_make(struct rsa *k, int bits);		/* bits is a multiple of 128 */
/* With d, p and q set, calculates part, and looks if all of it fits together. */
bool rsa_complete(struct rsa *k);
/* in and out have the size of n. Also what opens something for its owner. */
bool rsa_secret(const struct rsa *k, const uint8_t *in, uint8_t *out);
bool rsa_public(const struct rsa *k, const uint8_t *in, uint8_t *out);

/* Signatures of PKCS #1 1.5. The hash is its size: 36 is MD5 and SHA-1 behind each
 * other without a name, as TLS 1.0 wants it, and 20 is SHA-1, for checking old
 * ones. sig has the size of n. */
enum { RSA_MD5_SHA1 = 36, RSA_SHA1 = 20 };
bool rsa_sign(const struct rsa *k, int hash, const uint8_t *digest, uint8_t *sig);
bool rsa_fits(const struct rsa *k, int hash, const uint8_t *digest,
    const uint8_t *sig, size_t n);

#endif
