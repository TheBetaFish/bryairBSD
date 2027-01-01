/* SPDX-License-Identifier: 0BSD */
/* See http.h. */
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>

#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "base.h"
#include "http.h"
#include "tls.h"

enum {
	WAIT = 30,			/* seconds without an answer */
	HOPS = 8,			/* to another address */
	LINE_MOST = 16384,
	LINES_MOST = 200,
};

struct http {
	int fd;
	struct tls *tls;		/* or NULL */
	unsigned char in[16384];
	size_t at, end;
	enum { TO_END, COUNTED, CHUNKED } kind;
	uint64_t left;			/* of it, or of the chunk */
	bool begun, done, broken;
};

/* ---- The connection ---- */

static bool
ready(int fd, short what, int seconds)
{
	struct pollfd p = { fd, what, 0 };
	int64_t end = now_ms() + seconds * 1000;
	int n;

	do {
		int64_t left = end - now_ms();

		n = poll(&p, 1, left > 0 ? (int)left : 0);
	} while (n < 0 && errno == EINTR);
	return n > 0;
}

static ssize_t
plain_get(void *with, void *to, size_t n)
{
	int fd = *(const int *)with;
	ssize_t got;

	for (;;) {
		got = recv(fd, to, n, 0);
		if (got >= 0 || (errno != EAGAIN && errno != EINTR))
			return got;
		if (errno == EAGAIN && !ready(fd, POLLIN, WAIT))
			return -1;
	}
}

static bool
plain_send(void *with, const void *p, size_t n)
{
	int fd = *(const int *)with;
	const char *at = p;
	ssize_t did;

	while (n > 0) {
		did = send(fd, at, n, MSG_NOSIGNAL);
		if (did > 0) {
			at += did;
			n -= (size_t)did;
		} else if (did == 0 || (errno != EAGAIN && errno != EINTR) ||
		    (errno == EAGAIN && !ready(fd, POLLOUT, WAIT)))
			return false;
	}
	return true;
}

static int
dial(const char *host, int port)
{
	struct addrinfo hints = { .ai_socktype = SOCK_STREAM }, *all, *a;
	char number[16];
	int fd = -1, e;
	socklen_t len;

	snprintf(number, sizeof(number), "%d", port);
	if (getaddrinfo(host, number, &hints, &all) != 0)
		return -1;
	for (a = all; a != NULL; a = a->ai_next) {
		fd = socket(a->ai_family, a->ai_socktype | SOCK_CLOEXEC |
		    SOCK_NONBLOCK, a->ai_protocol);
		if (fd < 0)
			continue;
		if (connect(fd, a->ai_addr, a->ai_addrlen) == 0)
			break;
		e = errno;
		len = sizeof(e);
		if (e == EINPROGRESS && ready(fd, POLLOUT, a->ai_next != NULL ?
		    5 : WAIT) && getsockopt(fd, SOL_SOCKET, SO_ERROR, &e,
		    &len) == 0 && e == 0)
			break;
		close(fd);
		fd = -1;
	}
	freeaddrinfo(all);
	return fd;
}

/* ---- Reading ---- */

static ssize_t
fill(struct http *h)
{
	ssize_t n = h->tls != NULL ? tls_read(h->tls, &h->fd, h->in,
	    sizeof(h->in)) : plain_get(&h->fd, h->in, sizeof(h->in));

	h->at = 0;
	h->end = n > 0 ? (size_t)n : 0;
	return n;
}

static bool
say(struct http *h, const char *what)
{
	return h->tls != NULL ? tls_write(h->tls, &h->fd, what, strlen(what)) :
	    plain_send(&h->fd, what, strlen(what));
}

/* A line without its end. False if it's too long, or none */
static bool
line_get(struct http *h, char *line)
{
	size_t n = 0;

	for (;;) {
		if (h->at == h->end && fill(h) <= 0)
			return false;
		if (h->in[h->at] == '\n') {
			h->at++;
			break;
		}
		if (n == LINE_MOST - 1 || h->in[h->at] == '\0')
			return false;
		line[n++] = (char)h->in[h->at++];
	}
	if (n > 0 && line[n - 1] == '\r')
		n--;
	line[n] = '\0';
	return true;
}

/* A number up to one of these, which has to be there. False if it isn't one */
static bool
number_get(const char *s, int base, const char *ends, uint64_t *to)
{
	uint64_t v = 0;
	int d;

	if (hex_digit(*s) < 0 || hex_digit(*s) >= base)
		return false;
	for (; (d = hex_digit(*s)) >= 0 && d < base; s++) {
		if (v > (UINT64_MAX >> 5))
			return false;
		v = v * (unsigned)base + (unsigned)d;
	}
	*to = v;
	return *s == '\0' || strchr(ends, *s) != NULL;
}

/* The next chunk begins, or that was the last one. */
static bool
chunk_next(struct http *h)
{
	char line[LINE_MOST];
	int i;

	if (h->begun && (!line_get(h, line) || line[0] != '\0'))
		return false;
	h->begun = true;
	if (!line_get(h, line) || !number_get(line, 16, "; \t", &h->left))
		return false;
	if (h->left > 0)
		return true;
	for (i = 0; i < LINES_MOST; i++) {
		if (!line_get(h, line))
			return false;
		if (line[0] == '\0') {
			h->done = true;
			return true;
		}
	}
	return false;
}

ssize_t
http_read(struct http *h, void *to, size_t n)
{
	ssize_t got;

	if (h->broken)
		return -1;
	if (h->kind == CHUNKED && h->left == 0 && !h->done && !chunk_next(h))
		goto broken;
	if (h->done || n == 0 || (h->kind == COUNTED && h->left == 0))
		return 0;
	if (h->at == h->end) {
		got = fill(h);
		if (got == 0 && h->kind == TO_END) {
			h->done = true;
			return 0;
		}
		if (got <= 0)
			goto broken;
	}
	n = n < h->end - h->at ? n : h->end - h->at;
	if (h->kind != TO_END) {
		n = n < h->left ? n : (size_t)h->left;
		h->left -= n;
	}
	memcpy(to, h->in + h->at, n);
	h->at += n;
	return (ssize_t)n;
broken:
	h->broken = true;
	return -1;
}

void
http_close(struct http *h)
{
	if (h == NULL)
		return;
	tls_free(h->tls);
	if (h->fd >= 0)
		close(h->fd);
	free(h);
}

/* ---- Asking ---- */

/* The host as it's said to the server */
static void
host_add(struct buf *b, const struct url *u, bool port)
{
	bool six = strchr(u->host, ':') != NULL;

	buf_printf(b, six ? "[%s]" : "%s", u->host);
	if (port)
		buf_printf(b, ":%d", u->port);
}

/* Where https_proxy says that all goes through, if it does */
static bool
proxy_for(const struct url *u, struct url *to)
{
	const char *proxy = getenv("https_proxy"), *no = getenv("no_proxy");
	size_t n;

	if (proxy == NULL)
		proxy = getenv("HTTPS_PROXY");
	if (strcmp(u->scheme, "https") != 0 || proxy == NULL || *proxy == '\0')
		return false;
	for (; no != NULL && *no != '\0'; no += n + (no[n] != '\0')) {
		n = strcspn(no, ",");
		if (same_n(no, n, u->host) || same_n(no, n, "*"))
			return false;
	}
	return url_split(proxy, to) && strcmp(to->scheme, "http") == 0;
}

static struct http *
connect_to(const struct url *u, const char **why)
{
	static const struct tls_way way = { plain_get, plain_send };
	struct http *h = xcalloc(1, sizeof(*h));
	struct buf b = { 0 };
	struct url proxy;
	char line[LINE_MOST];
	bool through = proxy_for(u, &proxy), good, unsafe = false;
	int i;

	*why = "There's no connection.";
	h->fd = dial(through ? proxy.host : u->host, through ? proxy.port :
	    u->port);
	if (h->fd < 0)
		goto bad;
	if (through) {
		buf_str(&b, "CONNECT ");
		host_add(&b, u, true);
		buf_str(&b, " HTTP/1.1\r\nHost: ");
		host_add(&b, u, true);
		buf_str(&b, "\r\n\r\n");
		good = say(h, b.p) && line_get(h, line) && starts(line,
		    "HTTP/1.") && strncmp(line + 8, " 200", 4) == 0;
		buf_free(&b);
		for (i = 0; good && line[0] != '\0'; i++)
			good = i < LINES_MOST && line_get(h, line);
		/* The server waits until we begin. */
		if (!good || h->at != h->end)
			goto bad;
	}
	if (strcmp(u->scheme, "https") == 0) {
		h->tls = tls_new(u->host, &way);
		if (!tls_connect(h->tls, &h->fd)) {
			tls_error(h->tls, &unsafe);
			if (unsafe)
				*why = "The server can't prove who it is.";
			goto bad;
		}
	}
	return h;
bad:
	http_close(h);
	return NULL;
}

static const char *
value_of(const char *line, const char *name)
{
	size_t n = strlen(name);

	if (!starts(line, name) || line[n] != ':')
		return NULL;
	line += n + 1;
	return line + strspn(line, " \t");
}

/* The answer's first lines. If it has moved, to is where, which has to be freed. */
static bool
heads_get(struct http *h, uint64_t offset, int *status, char **to)
{
	char line[LINE_MOST];
	const char *v;
	uint64_t n, size = 0, from = 0;
	bool sized = false, chunked = false, odd = false;
	int i, turn;

	*to = NULL;
	for (turn = 0;; turn++) {
		if (turn == 10 || !line_get(h, line) || !starts(line,
		    "HTTP/1.") || !is_digit(line[7]) || line[8] != ' ' ||
		    !number_get(line + 9, 10, " ", &n) || n < 100 || n > 999)
			return false;
		*status = (int)n;
		for (i = 0;; i++) {
			if (i == LINES_MOST || !line_get(h, line))
				return false;
			if (line[0] == '\0')
				break;
			if ((v = value_of(line, "Content-Length")) != NULL) {
				if (!number_get(v, 10, " \t", &n) || (sized &&
				    n != size))
					odd = true;
				size = n;
				sized = true;
			} else if ((v = value_of(line, "Transfer-Encoding")) !=
			    NULL) {
				if (chunked || !same(v, "chunked"))
					odd = true;
				chunked = true;
			} else if ((v = value_of(line, "Content-Encoding")) !=
			    NULL) {
				if (!same(v, "identity"))
					odd = true;
			} else if ((v = value_of(line, "Content-Range")) !=
			    NULL) {
				if (!starts(v, "bytes ") || !number_get(v + 6,
				    10, "-", &from))
					odd = true;
			} else if ((v = value_of(line, "Location")) != NULL &&
			    *to == NULL)
				*to = xstrdup(v);
		}
		if (*status >= 200)
			break;
		/* "Wait a little", and more to come */
		free(*to);
		*to = NULL;
	}
	h->kind = chunked ? CHUNKED : sized ? COUNTED : TO_END;
	h->left = chunked ? 0 : size;
	/* When only a part is wanted, it has to be that one. */
	return !odd && (*status != 206 || from == offset);
}

/* What was sent if it doesn't know about parts */
static bool
skip(struct http *h, uint64_t n)
{
	static char over[16384];
	ssize_t got;

	for (; n > 0; n -= (uint64_t)got) {
		got = http_read(h, over, n < sizeof(over) ? (size_t)n :
		    sizeof(over));
		if (got <= 0)
			return false;
	}
	return true;
}

struct http *
http_get(const char *address, uint64_t offset, int *status, const char **why)
{
	char *url = url_join(NULL, address), *to, *next;
	struct http *h = NULL;
	struct buf b = { 0 };
	struct url u;
	bool good, safe = false;
	int i;

	*status = 0;
	for (i = 0; url != NULL; i++) {
		*why = "That address makes no sense.";
		if (i > HOPS || !url_split(url, &u) || u.host[0] == '\0' ||
		    (strcmp(u.scheme, "https") != 0 &&
		    strcmp(u.scheme, "http") != 0))
			break;
		/* What began encrypted stays so. */
		if (safe && strcmp(u.scheme, "https") != 0)
			break;
		safe = strcmp(u.scheme, "https") == 0;
		h = connect_to(&u, why);
		if (h == NULL)
			break;
		buf_str(&b, "GET ");
		if (u.path_len == 0 || u.path[0] != '/')
			buf_char(&b, '/');
		buf_add(&b, u.path, u.path_len);
		buf_str(&b, " HTTP/1.1\r\nHost: ");
		host_add(&b, &u, u.port != (safe ? 443 : 80));
		buf_str(&b, "\r\nUser-Agent: bryairBSD\r\nAccept: */*\r\n"
		    "Accept-Encoding: identity\r\nConnection: close\r\n");
		if (offset > 0)
			buf_printf(&b, "Range: bytes=%ju-\r\n",
			    (uintmax_t)offset);
		buf_str(&b, "\r\n");
		*why = "The connection broke.";
		*status = 0;
		good = strlen(b.p) == b.n && say(h, b.p) && heads_get(h,
		    offset, status, &to);
		buf_free(&b);
		b = (struct buf){ 0 };
		if (good && (*status == 206 || (*status == 200 && skip(h,
		    offset)))) {
			free(to);
			free(url);
			return h;
		}
		http_close(h);
		h = NULL;
		if (!good) {
			free(to);
			break;
		}
		*why = "The server doesn't have it.";
		if (to == NULL || (*status != 301 && *status != 302 &&
		    *status != 303 && *status != 307 && *status != 308)) {
			free(to);
			break;
		}
		next = url_join(url, to);
		free(to);
		free(url);
		url = next;
	}
	free(url);
	return NULL;
}
