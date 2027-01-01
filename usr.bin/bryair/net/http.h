/* SPDX-License-Identifier: 0BSD */
/* Getting a file from a web server: HTTP/1.1 from RFC 9110 and 9112 */
#ifndef HTTP_H
#define HTTP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

struct http;

/* Ask for what's at an address, from some place on. NULL if that didn't work: then
 * why says it, and status is what the server answered, or 0. */
struct http *http_get(const char *url, uint64_t offset, int *status,
    const char **why);

/* The same, with more to say. Zeros are the usual. */
struct http_want {
	uint64_t offset;
	int64_t since;		/* only if it's newer: if not, the status is 304 */
	int family;		/* AF_INET or AF_INET6, if it has to be that */
	int wait;		/* seconds without an answer */
	bool head;		/* not the file, only what it's like */
	bool direct;		/* no proxy */
	bool stay;		/* don't go on when it's somewhere else for now */
	const char *agent, *from;	/* who asks, and on what page that is */
};
struct http_info {
	int status;
	bool sized;		/* The server said how much it is, */
	uint64_t size;		/* all of it, */
	int64_t time;		/* and how old, or it's 0 */
};
struct http *http_ask(const char *url, const struct http_want *want,
    struct http_info *info, const char **why);

/* How many there were, 0 at its end, or -1 if the rest doesn't come */
ssize_t http_read(struct http *h, void *to, size_t n);
void http_close(struct http *h);

#endif
