/* SPDX-License-Identifier: 0BSD */
/* Addresses, from RFC 3986 and, for names in other alphabets, RFC 3492. */
#include "base.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int
usual_port(const char *scheme)
{
	return strcmp(scheme, "http") == 0 ? 80 :
	    strcmp(scheme, "https") == 0 ? 443 : 0;
}

/* The length of "scheme" in "scheme:rest", or 0. */
static size_t
scheme_len(const char *s)
{
	size_t n = 0;

	if (!is_alpha(s[0]))
		return 0;
	while (is_alpha(s[n]) || is_digit(s[n]) || s[n] == '+' ||
	    s[n] == '-' || s[n] == '.')
		n++;
	return s[n] == ':' ? n : 0;
}

bool
url_split(const char *url, struct url *u)
{
	size_t n = scheme_len(url), i, k = 0;
	const char *p, *end, *at, *colon = NULL;

	memset(u, 0, sizeof(*u));
	if (n == 0 || n >= sizeof(u->scheme))
		return false;
	for (i = 0; i < n; i++)
		u->scheme[i] = (char)lower(url[i]);
	p = url + n + 1;
	if (p[0] == '/' && p[1] == '/') {
		p += 2;
		end = p + strcspn(p, "/?#");
		for (at = p; at < end; at++)
			if (*at == '@')
				p = at + 1;	/* a name and a password */
		if (*p == '[') {
			for (at = p + 1; at < end && *at != ']'; at++)
				if (k < sizeof(u->host) - 1)
					u->host[k++] = (char)lower(*at);
			if (at == end)
				return false;
			if (at[1] == ':')
				colon = at + 1;
		} else
			for (at = p; at < end; at++) {
				if (*at == ':') {
					colon = at;
					break;
				}
				if (k == sizeof(u->host) - 1)
					return false;
				u->host[k++] = (char)lower(*at);
			}
		if (colon != NULL)
			for (at = colon + 1; at < end; at++) {
				if (!is_digit(*at) || u->port > 65535)
					return false;
				u->port = u->port * 10 + *at - '0';
			}
		if (u->port > 65535)
			return false;
		p = end;
	}
	if (u->port == 0)
		u->port = usual_port(u->scheme);
	u->path = p;
	u->path_len = strcspn(p, "#");
	if (p[u->path_len] == '#')
		u->frag = p + u->path_len + 1;
	return u->port == 0 || u->host[0] != '\0';
}

char *
url_origin(const char *url)
{
	struct url u;

	if (!(starts(url, "http:") || starts(url, "https:")) || !url_split(url,
	    &u))
		return xstrdup("null");
	return u.port == usual_port(u.scheme) ? xprintf(strchr(u.host, ':') !=
	    NULL ? "%s://[%s]" : "%s://%s", u.scheme, u.host) : xprintf(strchr(
	    u.host, ':') != NULL ? "%s://[%s]:%d" : "%s://%s:%d", u.scheme,
	    u.host, u.port);
}

bool
url_same_origin(const char *a, const char *b)
{
	char *x = url_origin(a), *y = url_origin(b);
	bool r = strcmp(x, y) == 0 && strcmp(x, "null") != 0;

	free(x);
	free(y);
	return r;
}

void
url_escape(struct buf *b, const char *s, size_t n, bool form)
{
	size_t i;

	for (i = 0; i < n; i++) {
		uint8_t c = (uint8_t)s[i];

		if (form ? is_alpha(c) || is_digit(c) || c == '-' ||
		    c == '_' || c == '.' || c == '*' : c > 32 && c < 127 &&
		    c != '"' && c != '<' && c != '>' && c != '`')
			buf_char(b, (char)c);
		else if (form && c == ' ')
			buf_char(b, '+');
		else
			buf_printf(b, "%%%02X", c);
	}
}

char *
url_unescape(const char *s, size_t n, size_t *len)
{
	char *out = xmalloc(n + 1);
	size_t i, k = 0;

	for (i = 0; i < n; i++) {
		if (s[i] == '%' && i + 2 < n && hex_digit(s[i + 1]) >= 0 &&
		    hex_digit(s[i + 2]) >= 0) {
			out[k++] = (char)(hex_digit(s[i + 1]) << 4 |
			    hex_digit(s[i + 2]));
			i += 2;
		} else
			out[k++] = s[i];
	}
	out[k] = '\0';
	if (len != NULL)
		*len = k;
	return out;
}

/* One part of a name, as "xn--" and ASCII. */
static void
punycode(struct buf *out, const char *s, size_t len)
{
	uint32_t ch[64], n = 128, delta = 0, m;
	int count = 0, basic = 0, done, bias = 72, i;
	const char *end = s + len;
	bool first = true;

	while (s < end && count < 64)
		ch[count++] = utf8_get(&s, end);
	for (i = 0; i < count; i++)
		if (ch[i] < 128)
			basic++;
	if (basic == count) {
		for (i = 0; i < count; i++)
			buf_char(out, (char)lower((int)ch[i]));
		return;
	}
	buf_str(out, "xn--");
	for (i = 0; i < count; i++)
		if (ch[i] < 128)
			buf_char(out, (char)lower((int)ch[i]));
	if (basic > 0)
		buf_char(out, '-');
	for (done = basic; done < count; delta++, n++) {
		m = 0xffffffff;
		for (i = 0; i < count; i++)
			if (ch[i] >= n && ch[i] < m)
				m = ch[i];
		delta += (m - n) * (uint32_t)(done + 1);
		n = m;
		for (i = 0; i < count; i++) {
			uint32_t q = delta, t;
			int k;

			if (ch[i] < n)
				delta++;
			if (ch[i] != n)
				continue;
			for (k = 36;; k += 36) {
				t = k <= bias ? 1 : k >= bias + 26 ? 26 :
				    (uint32_t)(k - bias);
				if (q < t)
					break;
				m = t + (q - t) % (36 - t);
				buf_char(out, (char)(m < 26 ? 'a' + m :
				    '0' + m - 26));
				q = (q - t) / (36 - t);
			}
			buf_char(out, (char)(q < 26 ? 'a' + q : '0' + q - 26));
			delta = first ? delta / 700 : delta / 2;
			first = false;
			done++;
			delta += delta / (uint32_t)done;
			for (k = 0; delta > 455; k += 36)
				delta /= 35;
			bias = k + (int)(36 * delta / (delta + 38));
			delta = 0;
		}
	}
}

static void
host_add(struct buf *b, const char *s, size_t n)
{
	const char *end = s + n, *dot;

	if (n > 0 && s[0] == '[') {
		buf_add(b, s, n);
		return;
	}
	while (s < end) {
		for (dot = s; dot < end && *dot != '.' && *dot != ':'; dot++)
			;
		punycode(b, s, (size_t)(dot - s));
		if (dot < end)
			buf_char(b, *dot++);
		s = dot;
	}
}

/* Take out "." and "..". */
static void
path_add(struct buf *out, const char *p, size_t n)
{
	size_t start = out->n, i = 0, len;

	while (i < n) {
		/* p[i] is a slash */
		for (len = 1; i + len < n && p[i + len] != '/'; len++)
			;
		if (len == 3 && p[i + 1] == '.' && p[i + 2] == '.') {
			while (out->n > start && out->p[--out->n] != '/')
				;
			if (i + len == n)
				buf_char(out, '/');
		} else if (len == 2 && p[i + 1] == '.') {
			if (i + len == n)
				buf_char(out, '/');
		} else
			url_escape(out, p + i, len, false);
		i += len;
	}
	if (out->n == start)
		buf_char(out, '/');
}

char *
url_join(const char *base, const char *link)
{
	struct buf clean = { 0 }, out = { 0 }, path = { 0 };
	const char *p, *root, *root_end;
	struct url b;
	size_t n, len, q;

	/* Spaces around it and new lines in it don't count. */
	while (is_space(*link))
		link++;
	buf_add(&clean, "", 0);
	for (p = link; *p != '\0'; p++)
		if (*p != '\n' && *p != '\r' && *p != '\t')
			buf_char(&clean, *p);
	while (clean.n > 0 && clean.p[clean.n - 1] == ' ')
		clean.p[--clean.n] = '\0';
	p = clean.p;

	n = scheme_len(p);
	if (n > 0 && !(same_n(p, n, "http") || same_n(p, n, "https") ||
	    same_n(p, n, "file")))
		return clean.p;		/* data:, about:, mailto: and so on */
	if (n > 0 && base != NULL && p[n + 1] != '/' &&
	    starts(base, "http") && same_n(p, n, base) == false)
		p = p + n + 1;		/* "https:page" is very old */
	else if (n > 0) {
		size_t i;

		for (i = 0; i < n; i++)
			buf_char(&out, (char)lower(p[i]));
		buf_str(&out, "://");
		p += n + 1;
		while (*p == '/' || *p == '\\')
			p++;
		if (same_n(out.p, n, "file"))
			p--;
		else {
			len = strcspn(p, "/\\?#");
			if (len == 0)
				goto bad;
			host_add(&out, p, len);
			p += len;
		}
		goto have_host;
	}
	if (base == NULL || !url_split(base, &b))
		goto bad;
	if (b.port == 0 && strcmp(b.scheme, "file") != 0) {
		if (p[0] != '#')
			goto bad;
		buf_add(&out, base, strcspn(base, "#"));
		buf_str(&out, p);
		free(clean.p);
		return out.p;
	}
	if (p[0] == '/' && p[1] == '/') {
		buf_printf(&out, "%s://", b.scheme);
		p += 2;
		len = strcspn(p, "/?#");
		if (len == 0)
			goto bad;
		host_add(&out, p, len);
		p += len;
		goto have_host;
	}
	root = base;
	root_end = b.path;
	if (p[0] == '\0' || p[0] == '#') {
		buf_add(&out, base, strcspn(base, "#"));
		url_escape(&out, p, strlen(p), false);
		free(clean.p);
		return out.p;
	}
	buf_add(&out, root, (size_t)(root_end - root));
	if (p[0] != '/') {
		/* From the folder that the page is in. */
		q = 0;
		while (q < b.path_len && b.path[q] != '?')
			q++;
		if (p[0] != '?')
			while (q > 0 && b.path[q - 1] != '/')
				q--;
		buf_add(&path, b.path, q);
		if (path.n == 0)
			buf_char(&path, '/');
	}
have_host:
	len = strcspn(p, "?#");
	for (q = 0; q < len; q++)
		buf_char(&path, p[q] == '\\' ? '/' : p[q]);
	if (path.n > 0 && path.p[0] != '/')
		goto bad;
	path_add(&out, path.p != NULL ? path.p : "", path.n);
	url_escape(&out, p + len, strlen(p + len), false);
	buf_free(&path);
	buf_free(&clean);
	{
		struct url u;

		if (!url_split(out.p, &u)) {
			buf_free(&out);
			return NULL;
		}
	}
	return out.p;
bad:
	buf_free(&path);
	buf_free(&clean);
	buf_free(&out);
	return NULL;
}

char *
url_typed(const char *text)
{
	struct buf b = { 0 };
	const char *end, *p;
	bool address;
	char *r;
	size_t n;

	while (is_space(*text))
		text++;
	end = text + strlen(text);
	while (end > text && is_space(end[-1]))
		end--;
	n = scheme_len(text);
	if (text[0] == '/')
		buf_str(&b, "file://");
	else if (n == 0 || is_digit(text[n + 1])) {	/* host:8080 */
		size_t host = strcspn(text, "/?#: ");

		address = memchr(text, '.', host) != NULL && text[0] != '.' &&
		    host > 0 && text[host - 1] != '.';
		if (same_n(text, host, "localhost") || text[0] == '[')
			address = true;
		for (p = text; p < end; p++)
			if (*p == ' ')
				address = false;
		if (!address) {
			buf_str(&b, "https://html.duckduckgo.com/html/?q=");
			url_escape(&b, text, (size_t)(end - text), true);
			return b.p;
		}
		/* Things at home have no certificates. */
		buf_str(&b, strspn(text, "0123456789.") >= host ||
		    same_n(text, host, "localhost") || text[0] == '[' ?
		    "http://" : "https://");
	}
	buf_add(&b, text, (size_t)(end - text));
	r = url_join(NULL, b.p);
	buf_free(&b);
	return r;
}

bool
url_same_page(const char *a, const char *b)
{
	size_t n = strcspn(a, "#");

	return n == strcspn(b, "#") && strncmp(a, b, n) == 0;
}
