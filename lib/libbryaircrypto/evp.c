/* SPDX-License-Identifier: 0BSD */
/* Hashes, ciphers, and keys of any kind */
#include <string.h>

#include "own.h"

/* ---- Hashes ---- */

static const struct md md5 = { MD5_DIGEST_LENGTH }, sha1 = { SHA_DIGEST_LENGTH },
    sha256 = { SHA256_DIGEST_LENGTH }, sha384 = { SHA384_DIGEST_LENGTH },
    sha512 = { SHA512_DIGEST_LENGTH };

const EVP_MD *
EVP_md5(void)
{
	return &md5;
}

const EVP_MD *
EVP_sha1(void)
{
	return &sha1;
}

const EVP_MD *
EVP_sha256(void)
{
	return &sha256;
}

const EVP_MD *
EVP_sha384(void)
{
	return &sha384;
}

const EVP_MD *
EVP_sha512(void)
{
	return &sha512;
}

EVP_MD *
EVP_MD_meth_dup(const EVP_MD *m)
{
	EVP_MD *to = malloc(sizeof(*to));

	if (to)
		*to = *m;
	return to;
}

void
EVP_MD_meth_free(EVP_MD *m)
{
	free(m);
}

int
EVP_MD_get_block_size(const EVP_MD *m)
{
	return m->size <= SHA256_DIGEST_LENGTH ? 64 : 128;
}

struct md_ctx {
	struct hash h;
	const EVP_MD *md;
	EVP_PKEY *key;
};

EVP_MD_CTX *
EVP_MD_CTX_new(void)
{
	return calloc(1, sizeof(EVP_MD_CTX));
}

static void
md_clear(EVP_MD_CTX *c)
{
	EVP_PKEY_free(c->key);
	wipe(c, sizeof(*c));
}

void
EVP_MD_CTX_free(EVP_MD_CTX *c)
{
	if (c)
		md_clear(c);
	free(c);
}

int
EVP_MD_CTX_copy_ex(EVP_MD_CTX *to, const EVP_MD_CTX *c)
{
	if (!c->md)
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	if (to == c)
		return 1;
	md_clear(to);
	*to = *c;
	if (to->key)
		EVP_PKEY_up_ref(to->key);
	return 1;
}

const EVP_MD *
EVP_MD_CTX_get0_md(const EVP_MD_CTX *c)
{
	return c->md;
}

int
EVP_DigestInit_ex(EVP_MD_CTX *c, const EVP_MD *m, ENGINE *e)
{
	(void)e;
	if (m)
		c->md = m;
	if (!c->md)
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	hash_start(&c->h, c->md->size);
	return 1;
}

int
EVP_DigestUpdate(EVP_MD_CTX *c, const void *p, size_t n)
{
	if (!c->md)
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	if (n > 0)
		hash_add(&c->h, p, n);
	return 1;
}

int
EVP_DigestFinal_ex(EVP_MD_CTX *c, unsigned char *out, unsigned int *n)
{
	if (!c->md)
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	hash_end(&c->h, out);
	if (n)
		*n = (unsigned)c->md->size;
	return 1;
}

int
EVP_Digest(const void *p, size_t n, unsigned char *out, unsigned int *out_n,
    const EVP_MD *m, ENGINE *e)
{
	(void)e;
	hash_of(m->size, p, n, out);
	if (out_n)
		*out_n = (unsigned)m->size;
	return 1;
}

unsigned char *
SHA1(const unsigned char *p, size_t n, unsigned char *out)
{
	static _Thread_local unsigned char own[SHA_DIGEST_LENGTH];

	if (!out)
		out = own;
	hash_of(SHA_DIGEST_LENGTH, p, n, out);
	return out;
}

unsigned char *
SHA256(const unsigned char *p, size_t n, unsigned char *out)
{
	static _Thread_local unsigned char own[SHA256_DIGEST_LENGTH];

	if (!out)
		out = own;
	hash_of(SHA256_DIGEST_LENGTH, p, n, out);
	return out;
}

struct hmac_ctx_ {
	struct hmac first, now;
	const EVP_MD *md;
};

HMAC_CTX *
HMAC_CTX_new(void)
{
	return calloc(1, sizeof(HMAC_CTX));
}

void
HMAC_CTX_free(HMAC_CTX *c)
{
	if (c)
		wipe(c, sizeof(*c));
	free(c);
}

/* Without a key, it starts again with the last one. */
int
HMAC_Init_ex(HMAC_CTX *c, const void *key, int n, const EVP_MD *m, ENGINE *e)
{
	(void)e;
	if (n < 0 || (!key && (!c->md || (m && m->size != c->md->size))) ||
	    (!m && !c->md))
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	if (m)
		c->md = m;
	if (key)
		hmac_start(&c->first, c->md->size, key, (size_t)n);
	c->now = c->first;
	return 1;
}

int
HMAC_Update(HMAC_CTX *c, const unsigned char *p, size_t n)
{
	if (!c->md)
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	if (n > 0)
		hmac_add(&c->now, p, n);
	return 1;
}

int
HMAC_Final(HMAC_CTX *c, unsigned char *out, unsigned int *n)
{
	if (!c->md)
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	hmac_end(&c->now, out);
	if (n)
		*n = (unsigned)c->md->size;
	return 1;
}

unsigned char *
HMAC(const EVP_MD *m, const void *key, int key_n, const unsigned char *p, size_t n,
    unsigned char *out, unsigned int *out_n)
{
	static _Thread_local unsigned char own[EVP_MAX_MD_SIZE];
	struct hmac h;

	if (key_n < 0)
		return NULL;
	if (!out)
		out = own;
	hmac_start(&h, m->size, key, (size_t)key_n);
	hmac_add(&h, p, n);
	hmac_end(&h, out);
	if (out_n)
		*out_n = (unsigned)m->size;
	return out;
}

/* ---- Ciphers ---- */

_Static_assert(sizeof(AES_KEY) >= sizeof(struct aes), "AES_KEY is too small");

int
AES_set_encrypt_key(const unsigned char *key, int bits, AES_KEY *k)
{
	if (bits != 128 && bits != 192 && bits != 256)
		return -2;
	aes_start((struct aes *)(void *)k, key, (size_t)bits / 8);
	return 0;
}

void
AES_encrypt(const unsigned char *in, unsigned char *out, const AES_KEY *k)
{
	aes_seal((const struct aes *)(const void *)k, in, 1, out);
}

#define TYPE(name, mode, key, iv)					\
const EVP_CIPHER *							\
name(void)								\
{									\
	static const EVP_CIPHER type = { mode, key, iv };		\
									\
	return &type;							\
}

TYPE(EVP_aes_128_cbc, CBC, 16, 16)
TYPE(EVP_aes_192_cbc, CBC, 24, 16)
TYPE(EVP_aes_256_cbc, CBC, 32, 16)
TYPE(EVP_aes_128_ctr, COUNT, 16, 16)
TYPE(EVP_aes_192_ctr, COUNT, 24, 16)
TYPE(EVP_aes_256_ctr, COUNT, 32, 16)
TYPE(EVP_aes_128_gcm, GCM, 16, 12)
TYPE(EVP_aes_256_gcm, GCM, 32, 12)

struct cipher_ctx {
	const EVP_CIPHER *type;
	bool seal, has_key;
	struct aes aes;
	uint8_t iv[EVP_MAX_IV_LENGTH];
	/* Only for GCM */
	struct aead aead;
	uint8_t next[12], tag[TAG];
	uint8_t *also;
	size_t also_n, also_room;
	enum { NOT_YET, DONE, BROKEN } state;
};

EVP_CIPHER_CTX *
EVP_CIPHER_CTX_new(void)
{
	return calloc(1, sizeof(EVP_CIPHER_CTX));
}

void
EVP_CIPHER_CTX_free(EVP_CIPHER_CTX *c)
{
	if (!c)
		return;
	free(c->also);
	wipe(c, sizeof(*c));
	free(c);
}

/* What's NULL, or -1 for seal, stays as it is. */
int
EVP_CipherInit(EVP_CIPHER_CTX *c, const EVP_CIPHER *t, const unsigned char *key,
    const unsigned char *iv, int seal)
{
	if (t)
		c->type = t;
	if (!c->type)
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	if (seal >= 0)
		c->seal = seal;
	if (key) {
		if (c->type->mode == GCM)
			aead_start(&c->aead, c->type->key == 16 ? AES_128_GCM :
			    AES_256_GCM, key);
		else
			aes_start(&c->aes, key, (size_t)c->type->key);
		c->has_key = true;
	}
	if (iv) {
		memcpy(c->iv, iv, (size_t)c->type->iv);
		memcpy(c->next, iv, sizeof(c->next));
	}
	c->also_n = 0;
	c->state = NOT_YET;
	return 1;
}

static int
gcm(EVP_CIPHER_CTX *c, unsigned char *out, const unsigned char *in, size_t n)
{
	bool end = !out && !in;
	uint8_t nothing[1], *p;

	if (!out && in) {			/* only checked */
		if (c->state != NOT_YET || n > (size_t)1 << 30)
			return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE) - 1;
		if (c->also_n + n > c->also_room) {
			if (!(p = realloc(c->also, c->also_n + n)))
				return wrong(ERR_LIB_EVP, EVP_R_NO_MEMORY) - 1;
			c->also = p;
			c->also_room = c->also_n + n;
		}
		if (n > 0)
			memcpy(c->also + c->also_n, in, n);
		c->also_n += n;
		return (int)n;
	}
	/* All of it has to come at once, which is how it's used. */
	if (!end && c->state != NOT_YET)
		return wrong(ERR_LIB_EVP, EVP_R_UNSUPPORTED) - 1;
	if (c->state == NOT_YET && (!end || n == 0)) {
		if (end) {
			out = nothing;
			in = nothing;
			n = 0;
		}
		c->state = DONE;
		if (c->seal) {
			aead_seal_apart(&c->aead, c->iv, c->also, c->also_n, in, n,
			    out, c->tag);
		} else if (!aead_open_apart(&c->aead, c->iv, c->also, c->also_n, in,
		    n, out, c->tag)) {
			memset(out, 0, n);
			c->state = BROKEN;
		}
	}
	if (!end)
		return (int)n;		/* If it's broken is said at the end. */
	n = c->state == DONE;
	c->state = NOT_YET;
	c->also_n = 0;
	return n ? 0 : wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE) - 1;
}

int
EVP_Cipher(EVP_CIPHER_CTX *c, unsigned char *out, const unsigned char *in,
    unsigned int n)
{
	if (!c->type || !c->has_key)
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE) - 1;
	if (c->type->mode == GCM)
		return gcm(c, out, in, n);
	if (c->type->mode == COUNT)
		aes_count(&c->aes, c->iv, in, n, out);
	else if (n % AES_BLOCK_SIZE)
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE) - 1;
	else if (c->seal)
		aes_cbc_seal(&c->aes, c->iv, in, n / AES_BLOCK_SIZE, out);
	else
		aes_cbc_open(&c->aes, c->iv, in, n / AES_BLOCK_SIZE, out);
	return 1;
}

int
EVP_CIPHER_CTX_ctrl(EVP_CIPHER_CTX *c, int what, int n, void *p)
{
	int i;

	if (!c->type || c->type->mode != GCM)
		return wrong(ERR_LIB_EVP, EVP_R_UNSUPPORTED);
	switch (what) {
	case EVP_CTRL_GCM_SET_IV_FIXED:		/* -1 is all of it. */
		if (n != -1 && (n < 4 || n > 4))
			return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
		memcpy(c->next, p, n == -1 ? 12 : (size_t)n);
		if (n != -1)
			random_bytes(c->next + n, 12 - (size_t)n);
		return 1;
	case EVP_CTRL_GCM_IV_GEN:		/* The last n bytes are wanted. */
		if (n < 1 || n > 12)
			n = 12;
		memcpy(c->iv, c->next, 12);
		memcpy(p, c->next + 12 - n, (size_t)n);
		for (i = 11; i >= 4 && ++c->next[i] == 0; i--)
			;
		return 1;
	case EVP_CTRL_GCM_SET_TAG:
		if (n != TAG || c->seal)
			return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
		memcpy(c->tag, p, TAG);
		return 1;
	case EVP_CTRL_GCM_GET_TAG:
		if (n < 1 || n > TAG || !c->seal)
			return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
		memcpy(p, c->tag, (size_t)n);
		return 1;
	}
	return wrong(ERR_LIB_EVP, EVP_R_UNSUPPORTED);
}

int
EVP_CIPHER_CTX_get_iv_length(const EVP_CIPHER_CTX *c)
{
	return c->type ? c->type->iv : 0;
}

int
EVP_CIPHER_CTX_get_key_length(const EVP_CIPHER_CTX *c)
{
	return c->type ? c->type->key : 0;
}

int
EVP_CIPHER_CTX_set_key_length(EVP_CIPHER_CTX *c, int n)
{
	return c->type && c->type->key == n ? 1 :
	    wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
}

int
EVP_CIPHER_CTX_get_updated_iv(EVP_CIPHER_CTX *c, void *p, size_t n)
{
	if (!c->type || n > (size_t)c->type->iv)
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	memcpy(p, c->iv, n);
	return 1;
}

unsigned char *
EVP_CIPHER_CTX_iv_noconst(EVP_CIPHER_CTX *c)
{
	return c->iv;
}

/* ---- Keys ---- */

EVP_PKEY *
EVP_PKEY_new(void)
{
	EVP_PKEY *k = calloc(1, sizeof(*k));

	if (k)
		k->used = 1;
	return k;
}

static void
key_clear(EVP_PKEY *k)
{
	RSA_free(k->rsa);
	EC_KEY_free(k->ec);
	k->rsa = NULL;
	k->ec = NULL;
	k->type = EVP_PKEY_NONE;
	k->has_secret = false;
	wipe(k->secret, sizeof(k->secret));
}

void
EVP_PKEY_free(EVP_PKEY *k)
{
	if (!k || --k->used > 0)
		return;
	key_clear(k);
	free(k);
}

int
EVP_PKEY_up_ref(EVP_PKEY *k)
{
	k->used++;
	return 1;
}

int
EVP_PKEY_get_base_id(const EVP_PKEY *k)
{
	return k->type;
}

int
EVP_PKEY_get_bits(const EVP_PKEY *k)
{
	return k->type == EVP_PKEY_RSA ? RSA_bits(k->rsa) :
	    k->type == EVP_PKEY_EC && k->ec->group.c ? k->ec->group.c->bits :
	    k->type == EVP_PKEY_ED25519 ? 253 : 0;
}

/* The most bytes that a signature can have */
int
EVP_PKEY_get_size(const EVP_PKEY *k)
{
	int n;

	if (k->type == EVP_PKEY_RSA)
		return (RSA_bits(k->rsa) + 7) / 8;
	if (k->type == EVP_PKEY_EC && k->ec->group.c) {
		n = 2 * (k->ec->group.c->bits / 8 + 1 + 2);
		return n + (n < 128 ? 2 : 3);
	}
	return k->type == EVP_PKEY_ED25519 ? SIGN_SIZE : 0;
}

/* Only the open part counts: 1 if it's the same, 0 if not, -1 if they can't be
 * compared. */
int
EVP_PKEY_cmp(const EVP_PKEY *a, const EVP_PKEY *b)
{
	uint8_t x[2][NIST_MOST], y[2][NIST_MOST];
	const struct nist *c;

	if (a->type != b->type)
		return -1;
	switch (a->type) {
	case EVP_PKEY_RSA:
		return a->rsa->n && a->rsa->e && b->rsa->n && b->rsa->e &&
		    !BN_cmp(a->rsa->n, b->rsa->n) && !BN_cmp(a->rsa->e, b->rsa->e);
	case EVP_PKEY_EC:
		c = a->ec->group.c;
		if (!c || c != b->ec->group.c || !a->ec->open || !b->ec->open ||
		    !nist_write(c, &a->ec->open->p, x[0], y[0]) ||
		    !nist_write(c, &b->ec->open->p, x[1], y[1]))
			return 0;
		return !memcmp(x[0], x[1], (size_t)c->size) &&
		    !memcmp(y[0], y[1], (size_t)c->size);
	case EVP_PKEY_ED25519:
		return !memcmp(a->open, b->open, sizeof(a->open));
	}
	return -2;
}

int
EVP_PKEY_assign(EVP_PKEY *k, int type, void *key)
{
	if (!key || (type != EVP_PKEY_RSA && type != EVP_PKEY_EC))
		return wrong(ERR_LIB_EVP, EVP_R_UNSUPPORTED);
	key_clear(k);
	k->type = type;
	if (type == EVP_PKEY_RSA)
		k->rsa = key;
	else
		k->ec = key;
	return 1;
}

int
EVP_PKEY_set1_RSA(EVP_PKEY *k, RSA *r)
{
	r->used++;
	return EVP_PKEY_assign(k, EVP_PKEY_RSA, r);
}

int
EVP_PKEY_set1_EC_KEY(EVP_PKEY *k, EC_KEY *e)
{
	e->used++;
	return EVP_PKEY_assign(k, EVP_PKEY_EC, e);
}

const RSA *
EVP_PKEY_get0_RSA(const EVP_PKEY *k)
{
	return k->rsa;
}

const EC_KEY *
EVP_PKEY_get0_EC_KEY(const EVP_PKEY *k)
{
	return k->ec;
}

RSA *
EVP_PKEY_get1_RSA(EVP_PKEY *k)
{
	if (k->rsa)
		k->rsa->used++;
	return k->rsa;
}

EC_KEY *
EVP_PKEY_get1_EC_KEY(EVP_PKEY *k)
{
	if (k->ec)
		k->ec->used++;
	return k->ec;
}

static EVP_PKEY *
raw(int type, const unsigned char *p, size_t n, bool secret)
{
	EVP_PKEY *k;

	if (type != EVP_PKEY_ED25519 || n != KEY_SIZE || !(k = EVP_PKEY_new())) {
		wrong(ERR_LIB_EVP, EVP_R_UNSUPPORTED);
		return NULL;
	}
	k->type = type;
	k->has_secret = secret;
	memcpy(secret ? k->secret : k->open, p, n);
	if (secret)
		sign_public(k->secret, k->open);
	return k;
}

EVP_PKEY *
EVP_PKEY_new_raw_private_key(int type, ENGINE *e, const unsigned char *p, size_t n)
{
	(void)e;
	return raw(type, p, n, true);
}

EVP_PKEY *
EVP_PKEY_new_raw_public_key(int type, ENGINE *e, const unsigned char *p, size_t n)
{
	(void)e;
	return raw(type, p, n, false);
}

static int
give(const EVP_PKEY *k, const uint8_t *from, bool there, unsigned char *p, size_t *n)
{
	if (k->type != EVP_PKEY_ED25519 || !there || (p && *n < KEY_SIZE))
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	if (p)
		memcpy(p, from, KEY_SIZE);
	*n = KEY_SIZE;
	return 1;
}

int
EVP_PKEY_get_raw_private_key(const EVP_PKEY *k, unsigned char *p, size_t *n)
{
	return give(k, k->secret, k->has_secret, p, n);
}

int
EVP_PKEY_get_raw_public_key(const EVP_PKEY *k, unsigned char *p, size_t *n)
{
	return give(k, k->open, true, p, n);
}

/* ---- Signatures ---- */

static bool
number(struct rsa_number *to, const BIGNUM *a)
{
	uint8_t t[RSA_MOST];
	bool fine;

	if (!a)
		return true;
	fine = bn_bytes(a, t, sizeof(t)) && rsa_set(to, t, sizeof(t));
	wipe(t, sizeof(t));
	return fine;
}

static bool
rsa_of(struct rsa *to, const RSA *r, bool secret)
{
	memset(to, 0, sizeof(*to));
	return r->n && r->e && number(&to->n, r->n) && number(&to->e, r->e) &&
	    (!secret || (r->d && number(&to->d, r->d) && number(&to->p, r->p) &&
	    number(&to->q, r->q) && number(&to->part, r->iqmp)));
}

static int
sign(const EVP_PKEY *k, int hash, const uint8_t *digest, uint8_t *sig, size_t *n)
{
	struct rsa r;
	uint8_t secret[NIST_MOST], a[NIST_MOST], b[NIST_MOST], *to = sig;
	const struct nist *c;
	struct bn x, y;
	struct ecdsa_sig s = { &x, &y };
	int fine;

	if (*n < (size_t)EVP_PKEY_get_size(k))
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	if (k->type == EVP_PKEY_RSA) {
		fine = rsa_of(&r, k->rsa, true) && rsa_sign(&r, hash, digest, sig);
		*n = r.n.n;
		rsa_clear(&r);
		return fine ? 1 : wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	}
	if (k->type != EVP_PKEY_EC || !(c = k->ec->group.c) || !k->ec->secret ||
	    !bn_bytes(k->ec->secret, secret, (size_t)c->size))
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	fine = nist_sign(c, secret, hash, digest, a, b) &&
	    BN_bin2bn(a, c->size, &x) && BN_bin2bn(b, c->size, &y);
	wipe(secret, sizeof(secret));
	if (!fine || (fine = i2d_ECDSA_SIG(&s, &to)) < 0)
		return 0;
	*n = (size_t)fine;
	return 1;
}

/* 1 if it fits, 0 if not */
static int
fits(const EVP_PKEY *k, int hash, const uint8_t *digest, size_t digest_n,
    const uint8_t *sig, size_t n)
{
	struct rsa r;
	uint8_t a[4][NIST_MOST];
	const uint8_t *end = sig;
	const struct nist *c;
	ECDSA_SIG *s;
	size_t size;
	int fine;

	if (k->type == EVP_PKEY_RSA) {
		fine = digest_n == (size_t)hash && rsa_of(&r, k->rsa, false) &&
		    rsa_fits(&r, hash, digest, sig, n);
		rsa_clear(&r);
		return fine;
	}
	if (k->type != EVP_PKEY_EC || !(c = k->ec->group.c) || !k->ec->open ||
	    n > 1000 || !(s = d2i_ECDSA_SIG(NULL, &end, (long)n)))
		return 0;
	size = (size_t)c->size;
	fine = end == sig + n && nist_write(c, &k->ec->open->p, a[0], a[1]) &&
	    bn_bytes(s->r, a[2], size) && bn_bytes(s->s, a[3], size) &&
	    nist_fits(c, a[0], a[1], digest, digest_n, a[2], a[3]);
	ECDSA_SIG_free(s);
	return fine;
}

int
EVP_DigestSignInit(EVP_MD_CTX *c, EVP_PKEY_CTX **p, const EVP_MD *m, ENGINE *e,
    EVP_PKEY *k)
{
	if (p || (!m && k->type != EVP_PKEY_ED25519))
		return wrong(ERR_LIB_EVP, EVP_R_UNSUPPORTED);
	EVP_PKEY_up_ref(k);
	EVP_PKEY_free(c->key);
	c->key = k;
	return m ? EVP_DigestInit_ex(c, m, e) : 1;
}

int
EVP_DigestVerifyInit(EVP_MD_CTX *c, EVP_PKEY_CTX **p, const EVP_MD *m, ENGINE *e,
    EVP_PKEY *k)
{
	return EVP_DigestSignInit(c, p, m, e, k);
}

/* Without sig, it only says how much there could be. */
int
EVP_DigestSign(EVP_MD_CTX *c, unsigned char *sig, size_t *sig_n, const unsigned char *p,
    size_t n)
{
	uint8_t digest[HASH_MOST];

	if (!c->key)
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	if (!sig) {
		*sig_n = (size_t)EVP_PKEY_get_size(c->key);
		return 1;
	}
	if (c->key->type == EVP_PKEY_ED25519) {
		if (!c->key->has_secret || *sig_n < SIGN_SIZE)
			return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
		sign_make(c->key->secret, p, n, sig);
		*sig_n = SIGN_SIZE;
		return 1;
	}
	return c->md && EVP_DigestUpdate(c, p, n) &&
	    EVP_DigestFinal_ex(c, digest, NULL) &&
	    sign(c->key, c->md->size, digest, sig, sig_n);
}

int
EVP_DigestVerify(EVP_MD_CTX *c, const unsigned char *sig, size_t sig_n,
    const unsigned char *p, size_t n)
{
	uint8_t digest[HASH_MOST];

	if (!c->key)
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	if (c->key->type == EVP_PKEY_ED25519)
		return sig_n == SIGN_SIZE && sign_fits(c->key->open, p, n, sig);
	return c->md && EVP_DigestUpdate(c, p, n) &&
	    EVP_DigestFinal_ex(c, digest, NULL) &&
	    fits(c->key, c->md->size, digest, (size_t)c->md->size, sig, sig_n);
}

/* ---- What takes several steps to set up ---- */

struct pkey_ctx {
	int type, bits, nid, padding;
	EVP_PKEY *key, *theirs;
	const EVP_MD *md;
	struct { uint8_t *p; size_t n; } salt, secret, info;
};

EVP_PKEY_CTX *
EVP_PKEY_CTX_new_id(int type, ENGINE *e)
{
	EVP_PKEY_CTX *c = NULL;

	(void)e;
	if (type == EVP_PKEY_RSA || type == EVP_PKEY_EC || type == EVP_PKEY_ED25519 ||
	    type == EVP_PKEY_HKDF)
		c = calloc(1, sizeof(*c));
	if (!c) {
		wrong(ERR_LIB_EVP, EVP_R_UNSUPPORTED);
		return NULL;
	}
	c->type = type;
	c->bits = 3072;
	return c;
}

EVP_PKEY_CTX *
EVP_PKEY_CTX_new(EVP_PKEY *k, ENGINE *e)
{
	EVP_PKEY_CTX *c = EVP_PKEY_CTX_new_id(k->type, e);

	if (c) {
		EVP_PKEY_up_ref(k);
		c->key = k;
		if (k->ec)
			c->nid = k->ec->group.nid;
	}
	return c;
}

void
EVP_PKEY_CTX_free(EVP_PKEY_CTX *c)
{
	if (!c)
		return;
	EVP_PKEY_free(c->key);
	EVP_PKEY_free(c->theirs);
	if (c->secret.p)
		wipe(c->secret.p, c->secret.n);
	free(c->secret.p);
	free(c->salt.p);
	free(c->info.p);
	free(c);
}

int
EVP_PKEY_keygen_init(EVP_PKEY_CTX *c)
{
	return c->type != EVP_PKEY_HKDF;
}

int
EVP_PKEY_paramgen_init(EVP_PKEY_CTX *c)
{
	return c->type == EVP_PKEY_EC;
}

int
EVP_PKEY_CTX_set_rsa_keygen_bits(EVP_PKEY_CTX *c, int bits)
{
	if (c->type != EVP_PKEY_RSA || bits < 1024 || bits > BIG_MOST * 64)
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	c->bits = bits;
	return 1;
}

int
EVP_PKEY_CTX_set_ec_paramgen_curve_nid(EVP_PKEY_CTX *c, int nid)
{
	if (c->type != EVP_PKEY_EC)
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	c->nid = nid;
	return 1;
}

static BIGNUM *
bn_of(const struct rsa_number *a)
{
	return BN_bin2bn(a->p, (int)a->n, NULL);
}

/* The sizes that can be made are multiples of 128: it's the next one. */
static RSA *
new_rsa(int bits)
{
	RSA *to = RSA_new();
	struct rsa r;
	BIGNUM t;
	bool fine;

	memset(&r, 0, sizeof(r));
	fine = to && rsa_make(&r, (bits + 127) / 128 * 128) &&
	    (to->n = bn_of(&r.n)) && (to->e = bn_of(&r.e)) &&
	    (to->d = bn_of(&r.d)) && (to->p = bn_of(&r.p)) &&
	    (to->q = bn_of(&r.q)) && (to->iqmp = bn_of(&r.part)) &&
	    (to->dmp1 = BN_new()) && (to->dmq1 = BN_new()) &&
	    BN_sub(&t, to->p, BN_value_one()) && BN_mod(to->dmp1, to->d, &t, NULL) &&
	    BN_sub(&t, to->q, BN_value_one()) && BN_mod(to->dmq1, to->d, &t, NULL);
	wipe(&t, sizeof(t));
	rsa_clear(&r);
	if (!fine) {
		wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
		RSA_free(to);
		to = NULL;
	}
	return to;
}

static int
make(EVP_PKEY_CTX *c, EVP_PKEY **k, bool whole)
{
	EVP_PKEY *to;
	EC_KEY *ec = NULL;
	uint8_t seed[KEY_SIZE];
	int fine;

	if (c->type == EVP_PKEY_ED25519 && whole && !*k) {
		random_bytes(seed, sizeof(seed));
		*k = raw(c->type, seed, sizeof(seed), true);
		wipe(seed, sizeof(seed));
		return *k != NULL;
	}
	if (!(to = *k ? *k : EVP_PKEY_new()))
		return 0;
	if (c->type == EVP_PKEY_RSA && whole) {
		fine = EVP_PKEY_assign(to, EVP_PKEY_RSA, new_rsa(c->bits));
	} else {
		fine = c->type == EVP_PKEY_EC &&
		    (ec = EC_KEY_new_by_curve_name(c->nid)) &&
		    (!whole || EC_KEY_generate_key(ec)) &&
		    EVP_PKEY_set1_EC_KEY(to, ec);
		EC_KEY_free(ec);
	}
	if (fine)
		*k = to;
	else if (to != *k)
		EVP_PKEY_free(to);
	return fine;
}

int
EVP_PKEY_keygen(EVP_PKEY_CTX *c, EVP_PKEY **k)
{
	return make(c, k, true);
}

int
EVP_PKEY_paramgen(EVP_PKEY_CTX *c, EVP_PKEY **k)
{
	return make(c, k, false);
}

int
EVP_PKEY_CTX_set_rsa_padding(EVP_PKEY_CTX *c, int padding)
{
	return c->type == EVP_PKEY_RSA && padding == RSA_PKCS1_PADDING ? 1 :
	    wrong(ERR_LIB_EVP, EVP_R_UNSUPPORTED);
}

int
EVP_PKEY_CTX_set_signature_md(EVP_PKEY_CTX *c, const EVP_MD *m)
{
	c->md = m;
	return 1;
}

int
EVP_PKEY_CTX_set_hkdf_md(EVP_PKEY_CTX *c, const EVP_MD *m)
{
	return EVP_PKEY_CTX_set_signature_md(c, m);
}

#define MORE(what, from, size) do {					\
	uint8_t *more_;							\
									\
	if (c->type != EVP_PKEY_HKDF || size < 0 ||			\
	    !(more_ = realloc(what.p, what.n + (size_t)size + 1)))	\
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);		\
	if (size > 0)							\
		memcpy(more_ + what.n, from, (size_t)size);		\
	what.p = more_;							\
	what.n += (size_t)size;						\
	return 1;							\
} while (0)

int
EVP_PKEY_CTX_set1_hkdf_salt(EVP_PKEY_CTX *c, const unsigned char *p, int n)
{
	c->salt.n = 0;
	MORE(c->salt, p, n);
}

int
EVP_PKEY_CTX_set1_hkdf_key(EVP_PKEY_CTX *c, const unsigned char *p, int n)
{
	c->secret.n = 0;
	MORE(c->secret, p, n);
}

int
EVP_PKEY_CTX_add1_hkdf_info(EVP_PKEY_CTX *c, const unsigned char *p, int n)
{
	MORE(c->info, p, n);
}

int
EVP_PKEY_derive_init(EVP_PKEY_CTX *c)
{
	return c->type == EVP_PKEY_HKDF || (c->key && c->key->ec);
}

int
EVP_PKEY_derive_set_peer(EVP_PKEY_CTX *c, EVP_PKEY *theirs)
{
	if (!theirs->ec || !theirs->ec->open || !c->key || !c->key->ec ||
	    theirs->ec->group.nid != c->key->ec->group.nid)
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	EVP_PKEY_up_ref(theirs);
	EVP_PKEY_free(c->theirs);
	c->theirs = theirs;
	return 1;
}

int
EVP_PKEY_derive(EVP_PKEY_CTX *c, unsigned char *out, size_t *n)
{
	uint8_t key[HASH_MOST];
	size_t size;

	if (c->type == EVP_PKEY_HKDF) {
		if (!c->md || !c->secret.p || !out || *n > 255 * (size_t)c->md->size)
			return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
		hkdf_extract(c->md->size, c->salt.p, c->salt.n, c->secret.p,
		    c->secret.n, key);
		hkdf_expand(c->md->size, key, c->info.p, c->info.n, out, *n);
		wipe(key, sizeof(key));
		return 1;
	}
	if (!c->theirs || !c->key->ec)
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	size = (size_t)c->key->ec->group.c->size;
	if (!out) {
		*n = size;
		return 1;
	}
	if (*n < size)
		return wrong(ERR_LIB_EVP, EVP_R_BAD_VALUE);
	*n = size;
	return ECDH_compute_key(out, size, c->theirs->ec->open, c->key->ec, NULL) ==
	    (int)size;
}

int
EVP_PKEY_verify_init(EVP_PKEY_CTX *c)
{
	return c->key != NULL;
}

int
EVP_PKEY_verify(EVP_PKEY_CTX *c, const unsigned char *sig, size_t sig_n,
    const unsigned char *digest, size_t n)
{
	return c->key && (c->md || c->type == EVP_PKEY_EC) &&
	    fits(c->key, c->md ? c->md->size : 0, digest, n, sig, sig_n);
}
