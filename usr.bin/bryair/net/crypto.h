/* SPDX-License-Identifier: 0BSD */
/* Hashes, ciphers and signatures, for tls.c. Nothing here needs a library.
 * What's done with secrets takes the same time whatever they are. */
#ifndef CRYPTO_H
#define CRYPTO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void wipe(void *p, size_t n);
bool same_secret(const void *a, const void *b, size_t n);
void random_bytes(void *p, size_t n);

/* ---- Hashes ---- */

/* The number is the size in bytes. */
enum { SHA256 = 32, SHA384 = 48, SHA512 = 64, HASH_MOST = 64 };

struct hash {
	int size;
	uint64_t h[8], n;
	uint8_t part[128];
};

void hash_start(struct hash *h, int size);
void hash_add(struct hash *h, const void *p, size_t n);
void hash_end(struct hash *h, uint8_t *out);
void hash_of(int size, const void *p, size_t n, uint8_t *out);

struct hmac {
	struct hash in, out;
};

void hmac_start(struct hmac *h, int size, const void *key, size_t n);
void hmac_add(struct hmac *h, const void *p, size_t n);
void hmac_end(struct hmac *h, uint8_t *out);
void hkdf_extract(int size, const void *salt, size_t salt_n, const void *key,
    size_t key_n, uint8_t *out);
void hkdf_expand(int size, const uint8_t *key, const void *info, size_t info_n,
    uint8_t *out, size_t n);

/* A key from a password that somebody thought of: PBKDF2 with HMAC-SHA-256 of
 * RFC 8018. The rounds make it slow, so that guessing is, too. */
void key_from_word(const char *word, const uint8_t *salt, size_t salt_n, int rounds,
    uint8_t key[32]);

/* ---- Ciphers that notice changes ---- */

enum cipher { AES_128_GCM, AES_256_GCM, CHACHA20_POLY1305 };

struct aead {
	enum cipher kind;
	int rounds;
	uint8_t key[15][16];		/* of the rounds, or the key */
	uint64_t h[2];
	uint8_t powers[4][16];		/* of h, for the processor's way */
};

enum { TAG = 16 };

bool aes_is_fast(void);
void aead_start(struct aead *a, enum cipher kind, const uint8_t *key);
/* The output is TAG longer, and may be where the input is. */
void aead_seal(const struct aead *a, const uint8_t nonce[12], const void *also,
    size_t also_n, const uint8_t *in, size_t n, uint8_t *out);
/* n is with the tag. If it's false, there's nothing to be used in out. */
bool aead_open(const struct aead *a, const uint8_t nonce[12], const void *also,
    size_t also_n, const uint8_t *in, size_t n, uint8_t *out);

/* ---- Agreeing on a secret ---- */

/* The numbers are those of TLS. */
enum group { P256 = 23, P384 = 24, X25519 = 29 };

struct exchange {
	enum group group;
	uint8_t secret[48];
	uint8_t open[97];		/* to be sent */
	size_t open_n;
};

void exchange_start(struct exchange *e, enum group group);
/* With what the other side sent. Returns the secret's size, or 0. */
size_t exchange_end(const struct exchange *e, const uint8_t *theirs, size_t n,
    uint8_t *secret);

/* ---- Signatures ---- */

enum key_kind { KEY_NONE, KEY_RSA, KEY_P256, KEY_P384 };

struct public_key {
	enum key_kind kind;
	const uint8_t *a, *b;		/* RSA: n and e; else the point */
	size_t a_n, b_n;
};

enum sig_kind { SIG_PKCS1, SIG_PSS, SIG_ECDSA };

bool signature_fits(const struct public_key *k, enum sig_kind kind, int hash,
    const uint8_t *digest, const uint8_t *sig, size_t n);

#endif
