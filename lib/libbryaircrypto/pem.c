/* SPDX-License-Identifier: 0BSD */
/* Keys and certificates in files: DER is from X.690, the keys from RFC 8017, 5915,
 * 5958, 8018 and 8410, certificates from RFC 5280, and the text around all of it
 * from RFC 7468. Keys with passwords as they were before there was RFC 5958 have
 * RFC 1421's lines at the top. */
#include <ctype.h>
#include <string.h>

#include "own.h"

static const uint8_t name_rsa[] = { 0x2a, 0x86, 0x48, 0x86, 0xf7, 13, 1, 1, 1 },
    name_ec[] = { 0x2a, 0x86, 0x48, 0xce, 0x3d, 2, 1 },
    name_ed25519[] = { 0x2b, 0x65, 0x70 },
    name_word[] = { 0x2a, 0x86, 0x48, 0x86, 0xf7, 13, 1, 5, 13 },
    name_pbkdf2[] = { 0x2a, 0x86, 0x48, 0x86, 0xf7, 13, 1, 5, 12 },
    /* HMAC with SHA-1 is 7, and with SHA-256, 384 and 512 it's 9, 10 and 11. */
    name_hmac[] = { 0x2a, 0x86, 0x48, 0x86, 0xf7, 13, 2, 9 },
    /* AES in CBC mode is 2, 22 and 42 for the three sizes. */
    name_aes[] = { 0x60, 0x86, 0x48, 1, 0x65, 3, 4, 1, 2 };

/* ---- DER ---- */

int
der_next(const struct der *in)
{
	return in->n > 0 ? in->p[0] : -1;
}

bool
der_get(struct der *in, int kind, struct der *what)
{
	size_t n, head = 2, more;

	if (in->n < 2 || in->p[0] != kind)
		return false;
	n = in->p[1];
	if (n >= 128) {
		more = n - 128;
		if (more < 1 || more > 4 || in->n < 2 + more || in->p[2] == 0)
			return false;
		for (n = 0; more > 0; more--)
			n = n << 8 | in->p[head++];
		if (n < 128)
			return false;
	}
	if (n > in->n - head)
		return false;
	in->p += head + n;
	in->n -= head + n;
	what->p = in->p - n;		/* They can be the same. */
	what->n = n;
	return true;
}

BIGNUM *
der_number(struct der *in)
{
	struct der a;

	if (!der_get(in, DER_NUMBER, &a) || a.n == 0 || a.n > RSA_MOST + 1 ||
	    a.p[0] & 128 || (a.n > 1 && a.p[0] == 0 && !(a.p[1] & 128)))
		return NULL;
	return BN_bin2bn(a.p, (int)a.n, NULL);
}

static bool
is(const struct der *a, const uint8_t *name, size_t n)
{
	return a->n == n && !memcmp(a->p, name, n);
}
#define IS(a, name) is(a, name, sizeof(name))

bool
write_start(struct writer *w, size_t room)
{
	w->at = w->room = room;
	w->full = false;
	w->p = malloc(room);
	return w->p != NULL;
}

void
write_bytes(struct writer *w, const void *p, size_t n)
{
	if (n > w->at) {
		w->full = true;
		return;
	}
	w->at -= n;
	if (n > 0)
		memcpy(w->p + w->at, p, n);
}

void
write_head(struct writer *w, int kind, size_t from)
{
	uint8_t head[6], *p = head + sizeof(head);
	size_t n = from - w->at, v;

	if (n < 128) {
		*--p = (uint8_t)n;
	} else {
		for (v = n; v > 0; v >>= 8)
			*--p = (uint8_t)v;
		v = (size_t)(head + sizeof(head) - p);
		*--p = (uint8_t)(128 | v);
	}
	*--p = (uint8_t)kind;
	write_bytes(w, p, (size_t)(head + sizeof(head) - p));
}

void
write_number(struct writer *w, const BIGNUM *a)
{
	uint8_t t[RSA_MOST + 1] = { 0 };
	size_t n = (size_t)BN_num_bits(a) / 8 + 1, end = w->at;

	bn_bytes(a, t + (n > RSA_MOST), n > RSA_MOST ? RSA_MOST : n);
	write_bytes(w, t, n);
	write_head(w, DER_NUMBER, end);
	wipe(t, sizeof(t));
}

void
write_small(struct writer *w, unsigned v)
{
	BIGNUM a = { .v = { v } };

	write_number(w, &a);
}

void
write_end(struct writer *w)
{
	if (w->p)
		wipe(w->p, w->room);
	free(w->p);
	w->p = NULL;
}

/* ---- The parts of keys ---- */

static RSA *
read_rsa(struct der in, bool secret)
{
	struct der list, version;
	RSA *r = RSA_new();
	BIGNUM **all[8], product;
	bool fine;

	if (!r)
		return NULL;
	all[0] = &r->n;
	all[1] = &r->e;
	all[2] = &r->d;
	all[3] = &r->p;
	all[4] = &r->q;
	all[5] = &r->dmp1;
	all[6] = &r->dmq1;
	all[7] = &r->iqmp;
	fine = der_get(&in, DER_LIST, &list) && (!secret ||
	    (der_get(&list, DER_NUMBER, &version) && version.n == 1 &&
	    version.p[0] == 0));
	for (int i = 0; fine && i < (secret ? 8 : 2); i++)
		fine = (*all[i] = der_number(&list)) != NULL;
	if (fine && secret) {
		uint64_t *t = calloc(BIG_MOST * 2, 8);

		/* Do p and q belong to n? */
		fine = t != NULL;
		if (fine) {
			big_mul(t, r->p->v, r->q->v, BIG_MOST);
			fine = big_is_zero(t + BIG_MOST, BIG_MOST);
			memcpy(product.v, t, sizeof(product.v));
			product.minus = false;
			fine = fine && !BN_cmp(&product, r->n);
			free(t);
		}
	}
	if (!fine || list.n > 0) {
		RSA_free(r);
		r = NULL;
	}
	return r;
}

static void
write_rsa(struct writer *w, const RSA *r, bool secret)
{
	const BIGNUM *all[] = { r->n, r->e, r->d, r->p, r->q, r->dmp1, r->dmq1,
	    r->iqmp };
	size_t end = w->at;

	for (int i = secret ? 7 : 1; i >= 0; i--) {
		if (all[i])
			write_number(w, all[i]);
		else
			w->full = true;
	}
	if (secret)
		write_small(w, 0);
	write_head(w, DER_LIST, end);
}

/* RFC 5915. The curve can be known from outside. */
static EC_KEY *
read_ec(struct der in, const struct ec_group *known)
{
	struct der list, t, name;
	struct ec_group g = { 0, NULL };
	EC_KEY *k = EC_KEY_new();
	BIGNUM secret = { .minus = false };
	EC_POINT p;
	bool fine;

	if (!k)
		return NULL;
	if (known)
		g = *known;
	memset(&t, 0, sizeof(t));
	fine = der_get(&in, DER_LIST, &list) && der_get(&list, DER_NUMBER, &t) &&
	    t.n == 1 && t.p[0] == 1 && der_get(&list, DER_BYTES, &t) &&
	    t.n <= NIST_MOST && BN_bin2bn(t.p, (int)t.n, &secret);
	if (fine && der_next(&list) == DER_OWN)
		fine = der_get(&list, DER_OWN, &t) && der_get(&t, DER_NAME, &name) &&
		    curve_name(name, &g) && (!known || known->nid == g.nid);
	fine = fine && g.c;
	if (fine) {
		k->group = g;
		fine = EC_KEY_set_private_key(k, &secret) &&
		    EC_POINT_mul(&g, &p, &secret, NULL, NULL, NULL) &&
		    EC_KEY_set_public_key(k, &p);
	}
	wipe(&secret, sizeof(secret));
	if (!fine) {
		EC_KEY_free(k);
		k = NULL;
	}
	return k;
}

static void
write_point(struct writer *w, const EC_KEY *k, int kind)
{
	uint8_t t[2 * NIST_MOST + 2] = { 0 };
	size_t n = 0, end = w->at;

	/* Bits begin with how many of the last ones don't count. */
	if (!k->open || !(n = EC_POINT_point2oct(&k->group, k->open,
	    POINT_CONVERSION_UNCOMPRESSED, t + 1, sizeof(t) - 1, NULL)))
		w->full = true;
	write_bytes(w, t, n + 1);
	write_head(w, kind, end);
}

static void
write_ec(struct writer *w, const EC_KEY *k, bool name)
{
	uint8_t secret[NIST_MOST];
	size_t end = w->at, here;

	if (!k->group.c || !k->secret ||
	    !bn_bytes(k->secret, secret, (size_t)k->group.c->size)) {
		w->full = true;
		return;
	}
	write_point(w, k, DER_BITS);
	write_head(w, DER_OWN + 1, end);
	if (name) {
		here = w->at;
		write_curve_name(w, &k->group);
		write_head(w, DER_OWN, here);
	}
	here = w->at;
	write_bytes(w, secret, (size_t)k->group.c->size);
	write_head(w, DER_BYTES, here);
	write_small(w, 1);
	write_head(w, DER_LIST, end);
	wipe(secret, sizeof(secret));
}

/* What kind of key it is */
static void
write_kind(struct writer *w, const EVP_PKEY *k)
{
	size_t end = w->at, here;

	if (k->type == EVP_PKEY_RSA)
		write_bytes(w, "\5\0", 2);
	else if (k->type == EVP_PKEY_EC)
		write_curve_name(w, &k->ec->group);
	here = w->at;
	if (k->type == EVP_PKEY_RSA)
		write_bytes(w, name_rsa, sizeof(name_rsa));
	else if (k->type == EVP_PKEY_EC)
		write_bytes(w, name_ec, sizeof(name_ec));
	else
		write_bytes(w, name_ed25519, sizeof(name_ed25519));
	write_head(w, DER_NAME, here);
	write_head(w, DER_LIST, end);
}

/* "PUBLIC KEY", and what's in a certificate */
static EVP_PKEY *
read_open(struct der *in)
{
	struct der list, kind, name, bits;
	struct ec_group g;
	EVP_PKEY *k = NULL;
	EC_KEY *ec;
	EC_POINT p;
	RSA *r;

	if (!der_get(in, DER_LIST, &list) || !der_get(&list, DER_LIST, &kind) ||
	    !der_get(&kind, DER_NAME, &name) || !der_get(&list, DER_BITS, &bits) ||
	    bits.n < 2 || bits.p[0] != 0 || !(k = EVP_PKEY_new()))
		goto broken;
	bits.p++;
	bits.n--;
	if (IS(&name, name_rsa)) {
		if (!(r = read_rsa(bits, false)))
			goto broken;
		EVP_PKEY_assign_RSA(k, r);
	} else if (IS(&name, name_ec)) {
		if (!der_get(&kind, DER_NAME, &name) || !curve_name(name, &g) ||
		    !EC_POINT_oct2point(&g, &p, bits.p, bits.n, NULL) ||
		    !(ec = EC_KEY_new_by_curve_name(g.nid)))
			goto broken;
		EC_KEY_set_public_key(ec, &p);
		EVP_PKEY_assign_EC_KEY(k, ec);
	} else if (IS(&name, name_ed25519) && bits.n == KEY_SIZE) {
		k->type = EVP_PKEY_ED25519;
		memcpy(k->open, bits.p, KEY_SIZE);
	} else {
		goto broken;
	}
	return k;
broken:
	EVP_PKEY_free(k);
	wrong(ERR_LIB_ASN1, EVP_R_DECODE_ERROR);
	return NULL;
}

static void
write_open(struct writer *w, const EVP_PKEY *k)
{
	size_t end = w->at;

	if (k->type == EVP_PKEY_RSA) {
		write_rsa(w, k->rsa, false);
		write_bytes(w, "\0", 1);
		write_head(w, DER_BITS, end);
	} else {
		write_point(w, k->ec, DER_BITS);
	}
	write_kind(w, k);
	write_head(w, DER_LIST, end);
}

/* "PRIVATE KEY" */
static EVP_PKEY *
read_secret(struct der in)
{
	struct der list, version, kind, name, bytes, inner;
	struct ec_group g;
	EVP_PKEY *k = NULL;
	EC_KEY *ec;
	RSA *r;

	if (!der_get(&in, DER_LIST, &list) || !der_get(&list, DER_NUMBER, &version) ||
	    !der_get(&list, DER_LIST, &kind) || !der_get(&kind, DER_NAME, &name) ||
	    !der_get(&list, DER_BYTES, &bytes))
		return NULL;
	if (IS(&name, name_ed25519))
		return der_get(&bytes, DER_BYTES, &inner) ?
		    EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519, NULL, inner.p,
		    inner.n) : NULL;
	if (!(k = EVP_PKEY_new()))
		return NULL;
	if (IS(&name, name_rsa) && (r = read_rsa(bytes, true))) {
		EVP_PKEY_assign_RSA(k, r);
	} else if (IS(&name, name_ec) && der_get(&kind, DER_NAME, &name) &&
	    curve_name(name, &g) && (ec = read_ec(bytes, &g))) {
		EVP_PKEY_assign_EC_KEY(k, ec);
	} else {
		EVP_PKEY_free(k);
		k = NULL;
	}
	return k;
}

static void
write_secret(struct writer *w, const EVP_PKEY *k)
{
	size_t end = w->at;

	if (k->type == EVP_PKEY_RSA) {
		write_rsa(w, k->rsa, true);
	} else if (k->type == EVP_PKEY_EC) {
		write_ec(w, k->ec, false);
	} else if (k->type == EVP_PKEY_ED25519 && k->has_secret) {
		write_bytes(w, k->secret, KEY_SIZE);
		write_head(w, DER_BYTES, end);
	} else {
		w->full = true;
	}
	write_head(w, DER_BYTES, end);
	write_kind(w, k);
	write_small(w, 0);
	write_head(w, DER_LIST, end);
}

/* ---- With a password ---- */

/* The way from before RFC 5958 makes the key with MD5, once. */
static void
old_key(const char *word, size_t n, const uint8_t iv[16], uint8_t *key, size_t size)
{
	struct hash h;
	uint8_t t[MD5_DIGEST_LENGTH];
	size_t at;

	for (at = 0; at < size; at += sizeof(t)) {
		hash_start(&h, MD5_DIGEST_LENGTH);
		if (at > 0)
			hash_add(&h, t, sizeof(t));
		hash_add(&h, word, n);
		hash_add(&h, iv, 8);
		hash_end(&h, t);
		memcpy(key + at, t, size - at < sizeof(t) ? size - at : sizeof(t));
	}
	wipe(t, sizeof(t));
}

/* Opens it where it is. The last bytes say how many of them don't count. */
static bool
open_with(const uint8_t *key, size_t size, const uint8_t iv[16], uint8_t *p, size_t *n)
{
	struct aes a;
	uint8_t at[16], last;
	bool fine;

	if (*n == 0 || *n % 16)
		return false;
	memcpy(at, iv, 16);
	aes_start(&a, key, size);
	aes_cbc_open(&a, at, p, *n / 16, p);
	wipe(&a, sizeof(a));
	last = p[*n - 1];
	fine = last > 0 && last <= 16;
	for (int i = 1; fine && i <= last; i++)
		fine = p[*n - (size_t)i] == last;
	if (fine)
		*n -= last;
	return fine;
}

static uint8_t *
seal_with(const uint8_t *key, size_t size, const uint8_t iv[16], const uint8_t *p,
    size_t *n)
{
	struct aes a;
	uint8_t at[16], *to;
	size_t more = 16 - *n % 16;

	if (!(to = malloc(*n + more)))
		return NULL;
	memcpy(to, p, *n);
	memset(to + *n, (int)more, more);
	*n += more;
	memcpy(at, iv, 16);
	aes_start(&a, key, size);
	aes_cbc_seal(&a, at, to, *n / 16, to);
	wipe(&a, sizeof(a));
	return to;
}

/* "ENCRYPTED PRIVATE KEY" */
static EVP_PKEY *
read_sealed(struct der in, const char *word, size_t word_n)
{
	struct der list, kind, name, both, make, cipher, salt, iv, bytes, t;
	BIGNUM *rounds = NULL;
	uint8_t key[32], *copy = NULL;
	EVP_PKEY *k = NULL;
	size_t size = 0;
	int hash = SHA_DIGEST_LENGTH;

	if (!der_get(&in, DER_LIST, &list) || !der_get(&list, DER_LIST, &kind) ||
	    !der_get(&list, DER_BYTES, &bytes) || !der_get(&kind, DER_NAME, &name) ||
	    !IS(&name, name_word) || !der_get(&kind, DER_LIST, &both) ||
	    !der_get(&both, DER_LIST, &make) || !der_get(&both, DER_LIST, &cipher) ||
	    !der_get(&make, DER_NAME, &name) || !IS(&name, name_pbkdf2) ||
	    !der_get(&make, DER_LIST, &t) || !der_get(&t, DER_BYTES, &salt) ||
	    !(rounds = der_number(&t)))
		goto unknown;
	if (der_next(&t) == DER_NUMBER && !der_get(&t, DER_NUMBER, &name))
		goto unknown;
	if (t.n > 0) {
		if (!der_get(&t, DER_LIST, &make) ||
		    !der_get(&make, DER_NAME, &name) || name.n != 8 ||
		    memcmp(name.p, name_hmac, 7))
			goto unknown;
		hash = name.p[7] == 7 ? SHA_DIGEST_LENGTH :
		    name.p[7] == 9 ? SHA256_DIGEST_LENGTH :
		    name.p[7] == 10 ? SHA384_DIGEST_LENGTH :
		    name.p[7] == 11 ? SHA512_DIGEST_LENGTH : 0;
	}
	if (der_get(&cipher, DER_NAME, &name) && name.n == 9 &&
	    !memcmp(name.p, name_aes, 8))
		size = name.p[8] == 2 ? 16 : name.p[8] == 22 ? 24 :
		    name.p[8] == 42 ? 32 : 0;
	if (!size || !hash || !der_get(&cipher, DER_BYTES, &iv) || iv.n != 16 ||
	    BN_num_bits(rounds) > 24 || !rounds->v[0] || !(copy = malloc(bytes.n + 1)))
		goto unknown;
	key_from_text(hash, word, word_n, salt.p, salt.n, (uint32_t)rounds->v[0], key,
	    size);
	memcpy(copy, bytes.p, bytes.n);
	t.p = copy;
	t.n = bytes.n;
	if (!open_with(key, size, iv.p, copy, &t.n) || !(k = read_secret(t)))
		wrong(ERR_LIB_PEM, PEM_R_BAD_DECRYPT);
	wipe(key, sizeof(key));
	wipe(copy, bytes.n);
	free(copy);
	BN_free(rounds);
	return k;
unknown:
	BN_free(rounds);
	wrong(ERR_LIB_EVP, EVP_R_UNSUPPORTED);
	return NULL;
}

enum { ROUNDS = 200000 };

static void
write_name(struct writer *w, const uint8_t *name, size_t n, int last)
{
	uint8_t t[16];
	size_t end = w->at;

	memcpy(t, name, n);
	if (last >= 0)
		t[n - 1] = (uint8_t)last;
	write_bytes(w, t, n);
	write_head(w, DER_NAME, end);
}

static void
write_octets(struct writer *w, const uint8_t *p, size_t n)
{
	size_t end = w->at;

	write_bytes(w, p, n);
	write_head(w, DER_BYTES, end);
}

/* Seals what's in w: AES-256-CBC, with a key made by PBKDF2 and HMAC-SHA-256 */
static bool
write_sealed(struct writer *w, const char *word, size_t n)
{
	uint8_t key[32], salt[16], iv[16], *sealed;
	size_t all = w->room - w->at, kind, make, t;

	random_bytes(salt, sizeof(salt));
	random_bytes(iv, sizeof(iv));
	key_from_text(SHA256_DIGEST_LENGTH, word, n, salt, sizeof(salt), ROUNDS, key,
	    sizeof(key));
	sealed = seal_with(key, sizeof(key), iv, w->p + w->at, &all);
	wipe(key, sizeof(key));
	if (!sealed)
		return false;
	wipe(w->p, w->room);
	w->at = w->room;
	write_octets(w, sealed, all);
	free(sealed);

	kind = t = w->at;
	write_octets(w, iv, sizeof(iv));
	write_name(w, name_aes, sizeof(name_aes), 42);
	write_head(w, DER_LIST, t);
	make = t = w->at;
	write_bytes(w, "\5\0", 2);
	write_name(w, name_hmac, sizeof(name_hmac), 9);
	write_head(w, DER_LIST, t);
	write_small(w, ROUNDS);
	write_octets(w, salt, sizeof(salt));
	write_head(w, DER_LIST, make);
	write_name(w, name_pbkdf2, sizeof(name_pbkdf2), -1);
	write_head(w, DER_LIST, make);
	write_head(w, DER_LIST, kind);
	write_name(w, name_word, sizeof(name_word), -1);
	write_head(w, DER_LIST, kind);
	write_head(w, DER_LIST, w->room);
	return !w->full;
}

/* ---- Text ---- */

struct bio {
	uint8_t *p;
	size_t n, room, at;
};

const BIO_METHOD *
BIO_s_mem(void)
{
	static const char memory;

	return (const BIO_METHOD *)(const void *)&memory;
}

BIO *
BIO_new(const BIO_METHOD *m)
{
	(void)m;
	return calloc(1, sizeof(BIO));
}

BIO *
BIO_new_mem_buf(const void *p, int n)
{
	BIO *b = BIO_new(BIO_s_mem());

	if (b && BIO_write(b, p, n < 0 ? (int)strlen(p) : n) < 0) {
		BIO_free(b);
		b = NULL;
	}
	return b;
}

int
BIO_free(BIO *b)
{
	if (!b)
		return 0;
	if (b->p)
		wipe(b->p, b->room);
	free(b->p);
	free(b);
	return 1;
}

int
BIO_write(BIO *b, const void *p, int n)
{
	size_t room;
	uint8_t *more;

	if (n < 0)
		return -1;
	if (b->n + (size_t)n + 1 > b->room) {
		room = (b->n + (size_t)n + 1) * 2;
		if (!(more = malloc(room)))
			return -1;
		if (b->n > 0)
			memcpy(more, b->p, b->n);
		if (b->p)
			wipe(b->p, b->room);
		free(b->p);
		b->p = more;
		b->room = room;
	}
	if (n > 0)
		memcpy(b->p + b->n, p, (size_t)n);
	b->n += (size_t)n;
	b->p[b->n] = '\0';
	return n;
}

long
BIO_ctrl(BIO *b, int what, long n, void *p)
{
	(void)n;
	if (what != BIO_CTRL_INFO)
		return 0;
	*(char **)p = (char *)b->p + b->at;
	return (long)(b->n - b->at);
}

static BIO *
bio_of(FILE *f)
{
	BIO *b = BIO_new(BIO_s_mem());
	char part[4096];
	size_t n;

	while (b && (n = fread(part, 1, sizeof(part), f)) > 0)
		if (b->n > 1 << 20 || BIO_write(b, part, (int)n) < 0) {
			BIO_free(b);
			b = NULL;
		}
	wipe(part, sizeof(part));
	return b;
}

struct pem {
	char label[40];
	const char *lines, *end;	/* with what's before an empty line */
};

/* The next one in b, whatever it is */
static bool
pem_find(BIO *b, struct pem *m)
{
	static const char begin[] = "-----BEGIN ";
	char last[60];
	const char *s, *e;
	size_t n;

	if (!b->p || !(s = strstr((char *)b->p + b->at, begin)))
		return false;
	s += sizeof(begin) - 1;
	if (!(e = strstr(s, "-----")) || (n = (size_t)(e - s)) >= sizeof(m->label) ||
	    memchr(s, '\n', n))
		return false;
	memcpy(m->label, s, n);
	m->label[n] = '\0';
	snprintf(last, sizeof(last), "-----END %s-----", m->label);
	m->lines = e + 5;
	if (!(m->end = strstr(m->lines, last)))
		return false;
	b->at = (size_t)(m->end + strlen(last) - (char *)b->p);
	return true;
}

static uint8_t *
from_64(const char *s, const char *end, size_t *n)
{
	uint8_t *p = malloc((size_t)(end - s) * 3 / 4 + 3), *to = p;
	uint32_t v = 0;
	int have = 0, over = 0, c;

	for (; p && s < end; s++) {
		c = (unsigned char)*s;
		if (isspace(c))
			continue;
		if (c == '=' && ++over <= 2)
			continue;
		c = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ?
		    c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 :
		    c == '+' ? 62 : c == '/' ? 63 : -1;
		if (c < 0 || over > 0) {
			free(p);
			return NULL;
		}
		v = v << 6 | (uint32_t)c;
		if (++have == 4) {
			*to++ = (uint8_t)(v >> 16);
			*to++ = (uint8_t)(v >> 8);
			*to++ = (uint8_t)v;
			have = 0;
		}
	}
	if (p && have + over != 0 && have + over != 4) {
		free(p);
		return NULL;
	}
	if (p && have >= 2)
		*to++ = (uint8_t)(v >> (have == 3 ? 10 : 4));
	if (p && have == 3)
		*to++ = (uint8_t)(v >> 2);
	if (p)
		*n = (size_t)(to - p);
	return p;
}

static bool
to_64(BIO *b, const char *label, const char *top, const uint8_t *p, size_t n)
{
	static const char letters[] =
	    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	char line[80];
	size_t i, at = 0;
	uint32_t v;
	bool fine;

	fine = BIO_write(b, line, snprintf(line, sizeof(line), "-----BEGIN %s-----\n",
	    label)) > 0 && BIO_write(b, top, (int)strlen(top)) >= 0;
	for (i = 0; i < n; i += 3) {
		v = (uint32_t)p[i] << 16 | (i + 1 < n ? (uint32_t)p[i + 1] << 8 : 0) |
		    (i + 2 < n ? p[i + 2] : 0);
		line[at++] = letters[v >> 18];
		line[at++] = letters[v >> 12 & 63];
		line[at++] = i + 1 < n ? letters[v >> 6 & 63] : '=';
		line[at++] = i + 2 < n ? letters[v & 63] : '=';
		if (at == 64 || i + 3 >= n) {
			line[at++] = '\n';
			fine = fine && BIO_write(b, line, (int)at) > 0;
			at = 0;
		}
	}
	fine = fine && BIO_write(b, line, snprintf(line, sizeof(line),
	    "-----END %s-----\n", label)) > 0;
	wipe(line, sizeof(line));
	return fine;
}

/* ---- Reading and writing them ---- */

static int
ask_for(pem_password_cb *ask, void *also, int writing, char *word, int size)
{
	int n = -1;

	if (ask)
		n = ask(word, size, writing, also);
	else if (also) {
		n = (int)strnlen(also, (size_t)size);
		memcpy(word, also, (size_t)n);
	}
	if (n < 0)
		wrong(ERR_LIB_PEM, PEM_R_BAD_PASSWORD_READ);
	return n;
}

/* "DEK-Info: AES-128-CBC,0123..." */
static bool
old_open(const struct pem *m, const char *body, uint8_t *p, size_t *n,
    pem_password_cb *ask, void *also)
{
	static const char info[] = "DEK-Info: AES-";
	char word[1024];
	uint8_t iv[16], key[32];
	const char *s = strstr(m->lines, info);
	unsigned v;
	int size, word_n;
	bool fine;

	if (!s || s > body)
		return wrong(ERR_LIB_EVP, EVP_R_UNSUPPORTED);
	size = atoi(s += sizeof(info) - 1);
	if ((size != 128 && size != 192 && size != 256) ||
	    strncmp(s + 3, "-CBC,", 5))
		return wrong(ERR_LIB_EVP, EVP_R_UNSUPPORTED);
	s += 8;
	for (int i = 0; i < 16; i++, s += 2) {
		if (!isxdigit((unsigned char)s[0]) || !isxdigit((unsigned char)s[1]) ||
		    sscanf(s, "%2x", &v) != 1)
			return wrong(ERR_LIB_ASN1, EVP_R_DECODE_ERROR);
		iv[i] = (uint8_t)v;
	}
	if ((word_n = ask_for(ask, also, 0, word, sizeof(word))) < 0)
		return false;
	old_key(word, (size_t)word_n, iv, key, (size_t)size / 8);
	fine = open_with(key, (size_t)size / 8, iv, p, n) ||
	    wrong(ERR_LIB_PEM, PEM_R_BAD_DECRYPT);
	wipe(key, sizeof(key));
	wipe(word, sizeof(word));
	return fine;
}

EVP_PKEY *
PEM_read_bio_PrivateKey(BIO *b, EVP_PKEY **to, pem_password_cb *ask, void *also)
{
	struct pem m;
	char word[1024];
	const char *body;
	uint8_t *p;
	struct der in;
	EVP_PKEY *k = NULL;
	EC_KEY *ec = NULL;
	RSA *r = NULL;
	size_t room;
	bool sealed;
	int n;

	do {
		if (!pem_find(b, &m)) {
			wrong(ERR_LIB_PEM, PEM_R_NO_START_LINE);
			return NULL;
		}
	} while (!strstr(m.label, "PRIVATE KEY"));
	body = m.lines;
	sealed = strstr(body, "Proc-Type: 4,ENCRYPTED") &&
	    strstr(body, "Proc-Type: 4,ENCRYPTED") < m.end;
	if (sealed) {
		const char *one = strstr(body, "\n\n"), *two = strstr(body, "\r\n\r\n");

		body = one && (!two || one < two) ? one : two;
	}
	if (!body || body > m.end || !(p = from_64(body, m.end, &in.n))) {
		wrong(ERR_LIB_ASN1, EVP_R_DECODE_ERROR);
		return NULL;
	}
	room = in.n;
	in.p = p;
	if (sealed && !old_open(&m, body, p, &in.n, ask, also))
		goto end;
	if (!strcmp(m.label, "PRIVATE KEY")) {
		k = read_secret(in);
	} else if (!strcmp(m.label, "ENCRYPTED PRIVATE KEY")) {
		if ((n = ask_for(ask, also, 0, word, sizeof(word))) >= 0)
			k = read_sealed(in, word, (size_t)n);
		wipe(word, sizeof(word));
		goto end;
	} else if (!strcmp(m.label, "RSA PRIVATE KEY")) {
		if ((r = read_rsa(in, true)) && (k = EVP_PKEY_new()))
			EVP_PKEY_set1_RSA(k, r);
	} else if (!strcmp(m.label, "EC PRIVATE KEY")) {
		if ((ec = read_ec(in, NULL)) && (k = EVP_PKEY_new()))
			EVP_PKEY_set1_EC_KEY(k, ec);
	}
	RSA_free(r);
	EC_KEY_free(ec);
	if (!k)
		wrong(ERR_LIB_ASN1, EVP_R_DECODE_ERROR);
end:
	wipe(p, room);
	free(p);
	if (k && to) {
		EVP_PKEY_free(*to);
		*to = k;
	}
	return k;
}

static uint8_t *
find_label(FILE *f, const char *label, struct der *in)
{
	BIO *b = bio_of(f);
	struct pem m;
	uint8_t *p = NULL;

	while (b && pem_find(b, &m))
		if (!strcmp(m.label, label)) {
			p = from_64(m.lines, m.end, &in->n);
			break;
		}
	BIO_free(b);
	in->p = p;
	if (!p)
		wrong(ERR_LIB_PEM, PEM_R_NO_START_LINE);
	return p;
}

EVP_PKEY *
PEM_read_PUBKEY(FILE *f, EVP_PKEY **to, pem_password_cb *ask, void *also)
{
	struct der in;
	uint8_t *p = find_label(f, "PUBLIC KEY", &in);
	EVP_PKEY *k = p ? read_open(&in) : NULL;

	(void)ask;
	(void)also;
	free(p);
	if (k && to)
		*to = k;
	return k;
}

RSA *
PEM_read_RSAPublicKey(FILE *f, RSA **to, pem_password_cb *ask, void *also)
{
	struct der in;
	uint8_t *p = find_label(f, "RSA PUBLIC KEY", &in);
	RSA *r = p ? read_rsa(in, false) : NULL;

	(void)ask;
	(void)also;
	free(p);
	if (r && to)
		*to = r;
	return r;
}

enum { ROOM = 12 * RSA_MOST };

/* The password: word, or what's asked for. It's in buf then. */
static const char *
word_of(const unsigned char *word, int *n, pem_password_cb *ask, void *also,
    char buf[1024])
{
	if (word)
		return (const char *)word;
	*n = ask_for(ask, also, 1, buf, 1024);
	return *n < 0 ? NULL : buf;
}

static int
write_old(BIO *b, const RSA *r, const EC_KEY *k, const EVP_CIPHER *t,
    const unsigned char *word, int n, pem_password_cb *ask, void *also)
{
	struct writer w;
	char asked[1024], top[100] = "";
	const char *label = r ? "RSA PRIVATE KEY" : "EC PRIVATE KEY", *text;
	uint8_t iv[16], key[32], *sealed = NULL;
	size_t size;
	int fine, at;

	if (!write_start(&w, ROOM))
		return 0;
	if (r)
		write_rsa(&w, r, true);
	else
		write_ec(&w, k, true);
	fine = !w.full && (!t || t->mode == CBC);
	size = w.room - w.at;
	if (fine && t) {
		if (!(text = word_of(word, &n, ask, also, asked))) {
			fine = 0;
		} else {
			random_bytes(iv, sizeof(iv));
			old_key(text, (size_t)n, iv, key, (size_t)t->key);
			sealed = seal_with(key, (size_t)t->key, iv, w.p + w.at, &size);
			at = snprintf(top, sizeof(top), "Proc-Type: 4,ENCRYPTED\n"
			    "DEK-Info: AES-%d-CBC,", t->key * 8);
			for (int i = 0; i < 16; i++)
				at += snprintf(top + at, sizeof(top) - (size_t)at,
				    "%02X", iv[i]);
			snprintf(top + at, sizeof(top) - (size_t)at, "\n\n");
			fine = sealed != NULL;
		}
		wipe(key, sizeof(key));
		wipe(asked, sizeof(asked));
	}
	fine = fine && to_64(b, label, top, sealed ? sealed : w.p + w.at, size);
	free(sealed);
	write_end(&w);
	return fine ? 1 : wrong(ERR_LIB_PEM, EVP_R_BAD_VALUE);
}

int
PEM_write_bio_RSAPrivateKey(BIO *b, const RSA *r, const EVP_CIPHER *t,
    const unsigned char *word, int n, pem_password_cb *ask, void *also)
{
	return write_old(b, r, NULL, t, word, n, ask, also);
}

int
PEM_write_bio_ECPrivateKey(BIO *b, const EC_KEY *k, const EVP_CIPHER *t,
    const unsigned char *word, int n, pem_password_cb *ask, void *also)
{
	return write_old(b, NULL, k, t, word, n, ask, also);
}

/* Any cipher means that it's sealed: how is decided here. */
int
PEM_write_bio_PrivateKey(BIO *b, const EVP_PKEY *k, const EVP_CIPHER *t,
    const unsigned char *word, int n, pem_password_cb *ask, void *also)
{
	struct writer w;
	char asked[1024];
	const char *text;
	bool fine;

	if (!write_start(&w, ROOM))
		return 0;
	write_secret(&w, k);
	fine = !w.full;
	if (fine && t) {
		text = word_of(word, &n, ask, also, asked);
		fine = text && write_sealed(&w, text, (size_t)n);
		wipe(asked, sizeof(asked));
	}
	fine = fine && to_64(b, t ? "ENCRYPTED PRIVATE KEY" : "PRIVATE KEY", "",
	    w.p + w.at, w.room - w.at);
	write_end(&w);
	return fine ? 1 : wrong(ERR_LIB_PEM, EVP_R_BAD_VALUE);
}

static int
to_file(FILE *f, BIO *b, int fine)
{
	fine = fine && fwrite(b->p, 1, b->n, f) == b->n;
	BIO_free(b);
	return fine;
}

int
PEM_write_RSAPrivateKey(FILE *f, const RSA *r, const EVP_CIPHER *t,
    const unsigned char *word, int n, pem_password_cb *ask, void *also)
{
	BIO *b = BIO_new(BIO_s_mem());

	return to_file(f, b, b && write_old(b, r, NULL, t, word, n, ask, also));
}

int
PEM_write_ECPrivateKey(FILE *f, const EC_KEY *k, const EVP_CIPHER *t,
    const unsigned char *word, int n, pem_password_cb *ask, void *also)
{
	BIO *b = BIO_new(BIO_s_mem());

	return to_file(f, b, b && write_old(b, NULL, k, t, word, n, ask, also));
}

static int
open_to_file(FILE *f, const char *label, const EVP_PKEY *k, bool bare)
{
	BIO *b = BIO_new(BIO_s_mem());
	struct writer w = { .p = NULL };
	int fine = b && write_start(&w, ROOM);

	if (fine) {
		if (bare)
			write_rsa(&w, k->rsa, false);
		else
			write_open(&w, k);
		fine = !w.full && to_64(b, label, "", w.p + w.at, w.room - w.at);
	}
	write_end(&w);
	return to_file(f, b, fine);
}

int
PEM_write_RSAPublicKey(FILE *f, const RSA *r)
{
	EVP_PKEY k = { .type = EVP_PKEY_RSA, .rsa = (RSA *)(uintptr_t)r };

	return open_to_file(f, "RSA PUBLIC KEY", &k, true);
}

int
PEM_write_RSA_PUBKEY(FILE *f, const RSA *r)
{
	EVP_PKEY k = { .type = EVP_PKEY_RSA, .rsa = (RSA *)(uintptr_t)r };

	return open_to_file(f, "PUBLIC KEY", &k, false);
}

int
PEM_write_EC_PUBKEY(FILE *f, const EC_KEY *e)
{
	EVP_PKEY k = { .type = EVP_PKEY_EC, .ec = (EC_KEY *)(uintptr_t)e };

	return open_to_file(f, "PUBLIC KEY", &k, false);
}

/* ---- Certificates, and what's in smart cards ---- */

struct octets {
	size_t n;
	uint8_t p[];
};

static struct octets *
octets_of(const uint8_t *p, size_t n)
{
	struct octets *s = malloc(sizeof(*s) + n + 1);

	if (s) {
		s->n = n;
		memcpy(s->p, p, n);
	}
	return s;
}

ASN1_OCTET_STRING *
d2i_ASN1_OCTET_STRING(ASN1_OCTET_STRING **to, const unsigned char **p, long n)
{
	struct der in = { *p, n > 0 ? (size_t)n : 0 }, a;
	struct octets *s;

	if (!der_get(&in, DER_BYTES, &a) || !(s = octets_of(a.p, a.n))) {
		wrong(ERR_LIB_ASN1, EVP_R_DECODE_ERROR);
		return NULL;
	}
	*p = in.p;
	if (to) {
		free(*to);
		*to = s;
	}
	return s;
}

void
ASN1_OCTET_STRING_free(ASN1_OCTET_STRING *s)
{
	free(s);
}

const unsigned char *
ASN1_STRING_get0_data(const ASN1_OCTET_STRING *s)
{
	return s->p;
}

int
ASN1_STRING_length(const ASN1_OCTET_STRING *s)
{
	return (int)s->n;
}

struct x509 {
	EVP_PKEY *key;
};

struct x509_name {
	char text[1024];
};

/* Only whose key it is matters here: nobody is asked if it's trusted. */
X509 *
d2i_X509(X509 **to, const unsigned char **p, long n)
{
	struct der in = { *p, n > 0 ? (size_t)n : 0 }, list, t;
	X509 *x;
	EVP_PKEY *k;
	int i;

	if (!der_get(&in, DER_LIST, &list) || !der_get(&list, DER_LIST, &list))
		goto broken;
	if (der_next(&list) == DER_OWN)
		der_get(&list, DER_OWN, &t);
	if (!der_get(&list, DER_NUMBER, &t))
		goto broken;
	/* How it's signed, by whom, how long it's valid, and who it's for */
	for (i = 0; i < 4; i++)
		if (!der_get(&list, DER_LIST, &t))
			goto broken;
	if (!(k = read_open(&list)))
		return NULL;
	if (!(x = malloc(sizeof(*x)))) {
		EVP_PKEY_free(k);
		return NULL;
	}
	x->key = k;
	*p = in.p;
	if (to) {
		X509_free(*to);
		*to = x;
	}
	return x;
broken:
	wrong(ERR_LIB_ASN1, EVP_R_DECODE_ERROR);
	return NULL;
}

X509 *
d2i_X509_bio(BIO *b, X509 **to)
{
	const uint8_t *p = b->p + b->at;
	X509 *x = b->p ? d2i_X509(to, &p, (long)(b->n - b->at)) : NULL;

	if (x)
		b->at = (size_t)(p - b->p);
	return x;
}

void
X509_free(X509 *x)
{
	if (x)
		EVP_PKEY_free(x->key);
	free(x);
}

EVP_PKEY *
X509_get_pubkey(X509 *x)
{
	EVP_PKEY_up_ref(x->key);
	return x->key;
}

X509_NAME *
d2i_X509_NAME(X509_NAME **to, const unsigned char **p, long n)
{
	static const struct { int nr; const char *name; } known[] = { { 3, "CN" },
	    { 6, "C" }, { 7, "L" }, { 8, "ST" }, { 10, "O" }, { 11, "OU" } };
	struct der in = { *p, n > 0 ? (size_t)n : 0 }, list, set, one, name, value;
	X509_NAME *x = calloc(1, sizeof(*x));
	size_t at = 0, i;

	if (!x || !der_get(&in, DER_LIST, &list))
		goto broken;
	while (list.n > 0) {
		if (!der_get(&list, DER_SET, &set) || !der_get(&set, DER_LIST, &one) ||
		    !der_get(&one, DER_NAME, &name) || one.n < 2 ||
		    !der_get(&one, der_next(&one), &value))
			goto broken;
		for (i = 0; i < 6; i++)
			if (name.n == 3 && name.p[0] == 0x55 && name.p[1] == 4 &&
			    name.p[2] == known[i].nr)
				break;
		if (at + value.n * 4 + 10 > sizeof(x->text))
			break;
		at += (size_t)snprintf(x->text + at, 10, "/%s=", i < 6 ?
		    known[i].name : "?");
		for (i = 0; i < value.n; i++)
			at += (size_t)snprintf(x->text + at, 5,
			    isprint(value.p[i]) ? "%c" : "\\x%02X", value.p[i]);
	}
	*p = in.p;
	if (to) {
		free(*to);
		*to = x;
	}
	return x;
broken:
	free(x);
	wrong(ERR_LIB_ASN1, EVP_R_DECODE_ERROR);
	return NULL;
}

void
X509_NAME_free(X509_NAME *n)
{
	free(n);
}

/* Without a buf it gives new memory. */
char *
X509_NAME_oneline(const X509_NAME *n, char *buf, int size)
{
	if (!buf)
		return strdup(n->text);
	if (size > 0)
		snprintf(buf, (size_t)size, "%s", n->text);
	return buf;
}
