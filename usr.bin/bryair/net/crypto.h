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
/* Not for anything new: two texts with the same one can be made. */
enum { MD5 = 16, SHA1 = 20 };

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
/* The same with any hash, and as long as you like */
void key_from_text(int size, const void *text, size_t text_n, const void *salt,
    size_t salt_n, uint32_t rounds, uint8_t *key, size_t n);

/* ---- AES on its own ---- */

enum { AES_BLOCK = 16 };

struct aes {
	int rounds;
	uint8_t key[15][AES_BLOCK];	/* of the rounds */
	uint8_t back[15][AES_BLOCK];	/* and for the way back */
};

void aes_start(struct aes *a, const uint8_t *key, size_t size);	/* 16, 24, 32 */
/* Blocks, each on its own. in and out may be the same. */
void aes_seal(const struct aes *a, const uint8_t *in, size_t blocks, uint8_t *out);
void aes_open(const struct aes *a, const uint8_t *in, size_t blocks, uint8_t *out);
/* Each block is mixed with the one before it. at goes on for the next call. */
void aes_cbc_seal(const struct aes *a, uint8_t at[AES_BLOCK], const uint8_t *in,
    size_t blocks, uint8_t *out);
void aes_cbc_open(const struct aes *a, uint8_t at[AES_BLOCK], const uint8_t *in,
    size_t blocks, uint8_t *out);
/* Counting blocks, as SP 800-38A has it: both ways are the same. at goes on by
 * every block that was begun. */
void aes_count(const struct aes *a, uint8_t at[AES_BLOCK], const uint8_t *in,
    size_t n, uint8_t *out);

/* ---- Ciphers that notice changes ---- */

enum cipher { AES_128_GCM, AES_256_GCM, CHACHA20_POLY1305 };

struct aead {
	enum cipher kind;
	struct aes aes;
	uint8_t key[32];		/* of ChaCha20 */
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
/* The same with the tag somewhere else, and not in n */
void aead_seal_apart(const struct aead *a, const uint8_t nonce[12], const void *also,
    size_t also_n, const uint8_t *in, size_t n, uint8_t *out, uint8_t tag[TAG]);
bool aead_open_apart(const struct aead *a, const uint8_t nonce[12], const void *also,
    size_t also_n, const uint8_t *in, size_t n, uint8_t *out,
    const uint8_t tag[TAG]);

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
