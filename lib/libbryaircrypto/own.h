/* SPDX-License-Identifier: 0BSD */
/* What's behind the names of openssl/bryair.h */
#ifndef OWN_H
#define OWN_H

#include <stdbool.h>

#include "big.h"
#include "crypto.h"
#include "nist.h"
#include "rsa.h"
#include "sign.h"

/* From here on SHA1 and SHA256 are functions. */
#include <openssl/bryair.h>

/* Anything above the size is 0: n parts are all that's ever there. */
struct bn {
	uint64_t v[BIG_MOST];
	bool minus;
};

struct rsa_key {
	_Atomic int used;
	BIGNUM *n, *e, *d, *p, *q, *dmp1, *dmq1, *iqmp;
};

struct ec_group {
	int nid;
	const struct nist *c;
};

struct ec_point {
	const struct nist *c;
	struct nist_point p;
};

struct ec_key {
	_Atomic int used;
	struct ec_group group;		/* c is NULL if there's none yet */
	BIGNUM *secret;
	EC_POINT *open;
};

struct ecdsa_sig {
	BIGNUM *r, *s;
};

struct pkey {
	_Atomic int used;
	int type;
	RSA *rsa;
	EC_KEY *ec;
	uint8_t open[KEY_SIZE], secret[KEY_SIZE];	/* Ed25519 */
	bool has_secret;
};

struct md {
	int size;
};

enum mode { CBC, COUNT, GCM };

struct cipher_type {
	enum mode mode;
	int key, iv;			/* sizes */
};

/* Remembers what went wrong, and is 0, so that it can be returned. */
int wrong(int library, int reason);

/* ---- DER: a kind, a size and then what's in it ---- */

enum { DER_NUMBER = 2, DER_BITS = 3, DER_BYTES = 4, DER_NULL = 5, DER_NAME = 6,
    DER_LIST = 0x30, DER_SET = 0x31, DER_OWN = 0xa0 };

struct der {
	const uint8_t *p;
	size_t n;
};

/* Takes the next thing from in. False if it's another kind, or broken. */
bool der_get(struct der *in, int kind, struct der *what);
int der_next(const struct der *in);		/* its kind, or -1 */
BIGNUM *der_number(struct der *in);		/* NULL if it's negative, too */

/* Written from the end to the front, as the sizes are known then */
struct writer {
	uint8_t *p;
	size_t at, room;
	bool full;
};
bool write_start(struct writer *w, size_t room);
void write_bytes(struct writer *w, const void *p, size_t n);
void write_head(struct writer *w, int kind, size_t from);	/* for w->at ... from */
void write_number(struct writer *w, const BIGNUM *a);
void write_small(struct writer *w, unsigned v);
void write_end(struct writer *w);

bool curve_name(struct der name, struct ec_group *g);
void write_curve_name(struct writer *w, const struct ec_group *g);
bool bn_bytes(const BIGNUM *a, uint8_t *p, size_t n);	/* with zeros in front */

#endif
