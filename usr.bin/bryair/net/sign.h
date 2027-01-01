/* SPDX-License-Identifier: 0BSD */
/* Signatures with Ed25519, from RFC 8032 */
#ifndef SIGN_H
#define SIGN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { KEY_SIZE = 32, SIGN_SIZE = 64 };

/* The part of a key that everyone may know */
void sign_public(const uint8_t secret[KEY_SIZE], uint8_t public[KEY_SIZE]);
void sign_make(const uint8_t secret[KEY_SIZE], const void *text, size_t n,
    uint8_t sign[SIGN_SIZE]);
/* Did the one with this key sign that? */
bool sign_fits(const uint8_t public[KEY_SIZE], const void *text, size_t n,
    const uint8_t sign[SIGN_SIZE]);

/* Keys in files are PEM text, as RFC 8410 has them, so other programs can read
 * them, too. */
bool key_read(const char *pem, bool secret, uint8_t key[KEY_SIZE]);
enum { PEM_MOST = 200 };
void key_write(char pem[PEM_MOST], bool secret, const uint8_t key[KEY_SIZE]);

#endif
