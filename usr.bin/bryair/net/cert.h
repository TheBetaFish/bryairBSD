/* SPDX-License-Identifier: 0BSD */
/* Certificates: whether a server is who it says it is */
#ifndef CERT_H
#define CERT_H

#include "crypto.h"

struct cert;

/* NULL if it's broken */
struct cert *cert_read(const uint8_t *der, size_t n);
void cert_free(struct cert *c);
const struct public_key *cert_key(const struct cert *c);

/* The first one is the server's, the others can help to get to one that the
 * system trusts. now is in seconds since 1970. Returns NULL if all is well, or
 * what's wrong. */
const char *cert_check(struct cert *const *all, int n, const char *host,
    int64_t now);
/* Trust these too, for tests: PEM text. Returns how many there were. */
int cert_trust(const char *pem, size_t n);

#endif
