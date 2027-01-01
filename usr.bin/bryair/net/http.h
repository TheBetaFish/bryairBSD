/* SPDX-License-Identifier: 0BSD */
/* Getting a file from a web server: HTTP/1.1 from RFC 9110 and 9112 */
#ifndef HTTP_H
#define HTTP_H

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

struct http;

/* Ask for what's at an address, from some place on. NULL if that didn't work: then
 * why says it, and status is what the server answered, or 0. */
struct http *http_get(const char *url, uint64_t offset, int *status,
    const char **why);
/* How many there were, 0 at its end, or -1 if the rest doesn't come */
ssize_t http_read(struct http *h, void *to, size_t n);
void http_close(struct http *h);

#endif
