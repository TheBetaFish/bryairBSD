/* SPDX-License-Identifier: 0BSD */
/* How geli(8) seals the key that's on the disk, out of our own AES. The kernel has
 * its own way for what comes after that. */
#include <sys/param.h>
#include <errno.h>
#include <string.h>
#include <strings.h>

#include <geom/eli/g_eli.h>
#include <crypto/camellia/camellia.h>

#include "aes.h"

/* Each block is mixed with the one before it, and the first one with nothing. XTS is
 * for sectors of a disk, and this isn't one, so it's done the same way for it. */
static int
crypt_key(u_int how, u_char *data, size_t n, const u_char *key, size_t bits, bool seal)
{
	u_char at[CAMELLIA_BLOCK_SIZE] = { 0 }, next[CAMELLIA_BLOCK_SIZE];
	camellia_ctx c;

	if (how == CRYPTO_NULL_CBC)
		return (0);
	if (n % sizeof(at) != 0 || (bits != 128 && bits != 192 && bits != 256))
		return (EINVAL);
	if (how == CRYPTO_AES_CBC || how == CRYPTO_AES_XTS) {
		eli_aes(data, n, key, bits / 8, seal);
		return (0);
	}
	if (how != CRYPTO_CAMELLIA_CBC)
		return (EINVAL);
	camellia_set_key(&c, key, (int)bits);
	for (; n > 0; n -= sizeof(at), data += sizeof(at)) {
		if (seal) {
			for (size_t i = 0; i < sizeof(at); i++)
				data[i] ^= at[i];
			camellia_encrypt(&c, data, data);
			memcpy(at, data, sizeof(at));
		} else {
			memcpy(next, data, sizeof(at));
			camellia_decrypt(&c, data, data);
			for (size_t i = 0; i < sizeof(at); i++)
				data[i] ^= at[i];
			memcpy(at, next, sizeof(at));
		}
	}
	explicit_bzero(&c, sizeof(c));
	return (0);
}

int
g_eli_crypto_encrypt(u_int how, u_char *data, size_t n, const u_char *key, size_t bits)
{
	return (crypt_key(how, data, n, key, bits, true));
}

int
g_eli_crypto_decrypt(u_int how, u_char *data, size_t n, const u_char *key, size_t bits)
{
	return (crypt_key(how, data, n, key, bits, false));
}
