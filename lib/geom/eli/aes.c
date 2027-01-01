/* SPDX-License-Identifier: 0BSD */
/* It's on its own, as the kernel's headers and crypto.h have the same names. */
#include "aes.h"
#include "crypto.h"

void
eli_aes(uint8_t *data, size_t n, const uint8_t *key, size_t size, bool seal)
{
	uint8_t at[AES_BLOCK] = { 0 };
	struct aes a;

	aes_start(&a, key, size);
	if (seal)
		aes_cbc_seal(&a, at, data, n / AES_BLOCK, data);
	else
		aes_cbc_open(&a, at, data, n / AES_BLOCK, data);
	wipe(&a, sizeof(a));
}
