/* SPDX-License-Identifier: 0BSD */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Seals or opens data where it is, with a key of size bytes. */
void eli_aes(uint8_t *data, size_t n, const uint8_t *key, size_t size, bool seal);
