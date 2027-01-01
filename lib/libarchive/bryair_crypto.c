/* SPDX-License-Identifier: 0BSD */
/* What libarchive needs for zip files with a password, out of our own ciphers:
 * the interfaces are those of archive_cryptor_private.h and
 * archive_hmac_private.h, and how it's done is in WinZip's AE-1 and AE-2. */
#include "archive_platform.h"

#include <stdlib.h>
#include <string.h>

#include "archive.h"
#include "archive_hmac_private.h"
#include "archive_cryptor_private.h"
#undef AES_BLOCK_SIZE
#include "crypto.h"

struct count {
	struct aes aes;
	uint64_t nr;			/* of the next block, the first is 1 */
	uint8_t mix[AES_BLOCK];
	int left;			/* in mix */
};

static int
make_key(const char *word, size_t word_n, const uint8_t *salt, size_t salt_n,
    unsigned rounds, uint8_t *key, size_t n)
{
	key_from_text(SHA1, word, word_n, salt, salt_n, rounds, key, n);
	return 0;
}

static int
start(archive_crypto_ctx *c, const uint8_t *key, size_t n)
{
	struct count *t;

	if ((n != 16 && n != 24 && n != 32) || !(t = calloc(1, sizeof(*t))))
		return -1;
	aes_start(&t->aes, key, n);
	t->nr = 1;
	c->p = t;
	return 0;
}

/* Nobody else counts with the smallest byte first, so it isn't aes_count(). */
static void
next(struct count *t, uint8_t *to)
{
	memset(to, 0, AES_BLOCK);
	for (int i = 0; i < 8; i++)
		to[i] = (uint8_t)(t->nr >> 8 * i);
	t->nr++;
}

static int
go_on(archive_crypto_ctx *c, const uint8_t *in, size_t n, uint8_t *out, size_t *out_n)
{
	struct count *t = c->p;
	uint8_t many[32 * AES_BLOCK];
	size_t i, size, blocks;

	if (n > *out_n)
		n = *out_n;
	*out_n = n;
	for (; n > 0 && t->left > 0; n--)
		*out++ = *in++ ^ t->mix[AES_BLOCK - t->left--];
	while (n > 0) {
		size = n < sizeof(many) ? n : sizeof(many);
		blocks = (size + AES_BLOCK - 1) / AES_BLOCK;
		for (i = 0; i < blocks; i++)
			next(t, many + i * AES_BLOCK);
		aes_seal(&t->aes, many, blocks, many);
		for (i = 0; i < size; i++)
			*out++ = *in++ ^ many[i];
		n -= size;
		if (size % AES_BLOCK) {
			memcpy(t->mix, many + (blocks - 1) * AES_BLOCK, AES_BLOCK);
			t->left = (int)(AES_BLOCK - size % AES_BLOCK);
		}
	}
	return 0;
}

static int
end(archive_crypto_ctx *c)
{
	if (c->p)
		wipe(c->p, sizeof(struct count));
	free(c->p);
	c->p = NULL;
	return 0;
}

const struct archive_cryptor __archive_cryptor = { make_key, start, go_on, end, start,
    go_on, end };

static int
mac_start(archive_hmac_sha1_ctx *c, const uint8_t *key, size_t n)
{
	if (!(c->p = malloc(sizeof(struct hmac))))
		return -1;
	hmac_start(c->p, SHA1, key, n);
	return 0;
}

static void
mac_add(archive_hmac_sha1_ctx *c, const uint8_t *p, size_t n)
{
	hmac_add(c->p, p, n);
}

static void
mac_end(archive_hmac_sha1_ctx *c, uint8_t *out, size_t *n)
{
	hmac_end(c->p, out);
	*n = SHA1;
}

static void
mac_clear(archive_hmac_sha1_ctx *c)
{
	if (c->p)
		wipe(c->p, sizeof(struct hmac));
	free(c->p);
	c->p = NULL;
}

const struct archive_hmac __archive_hmac = { mac_start, mac_add, mac_end, mac_clear };
