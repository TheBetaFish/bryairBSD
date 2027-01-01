/* SPDX-License-Identifier: 0BSD */
/* Encrypted connections: TLS 1.3 and 1.2, for the client's side */
#ifndef TLS_H
#define TLS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

struct tls;

/* How to send and to get bytes. Both wait until it's done. Reading returns how
 * many there were, 0 at the end and -1 if it went wrong. */
struct tls_way {
	ssize_t (*get)(void *with, void *to, size_t n);
	bool (*send)(void *with, const void *p, size_t n);
};

struct tls *tls_new(const char *host, const struct tls_way *way);
void tls_offer_h2(struct tls *t);	/* before connecting: HTTP/2, too */
bool tls_took_h2(const struct tls *t);
/* From now on another way, where get may return TLS_NOTHING instead of waiting:
 * then tls_some() does so, too. */
void tls_use(struct tls *t, const struct tls_way *way);
/* with is what the way gets. It can be another one each time. */
bool tls_connect(struct tls *t, void *with);
ssize_t tls_read(struct tls *t, void *with, void *to, size_t n);
/* The same, but it doesn't wait for another when there's nothing for us in the
 * next piece. */
enum { TLS_NOTHING = -2 };
ssize_t tls_some(struct tls *t, void *with, void *to, size_t n);
bool tls_more(const struct tls *t);	/* some of it is here already */
bool tls_write(struct tls *t, void *with, const void *p, size_t n);
/* What went wrong, or NULL; unsafe is when the certificate is no good. */
const char *tls_error(const struct tls *t, bool *unsafe);
void tls_free(struct tls *t);

#endif
