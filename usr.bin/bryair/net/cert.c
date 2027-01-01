/* SPDX-License-Identifier: 0BSD */
/* X.509 certificates, from RFC 5280, with names as RFC 9525 has them. What isn't
 * understood is refused. Whether a certificate was called back isn't checked. */
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "base.h"
#include "cert.h"

enum {
	DEEP = 8,		/* certificates in a row */
	TRIES = 40,		/* signatures looked at for one server */
	FILE_MOST = 16 * 1024 * 1024,
};

/* ---- DER ---- */

enum {
	BOOLEAN = 0x01, INTEGER = 0x02, BIT_STRING = 0x03, OCTETS = 0x04,
	OBJECT = 0x06, UTC_TIME = 0x17, TIME = 0x18, SEQUENCE = 0x30,
	PART = 0xa0,		/* + its number, with things in it */
	PLAIN = 0x80,		/* + its number, without */
};

struct der {
	const uint8_t *p;
	size_t n;
};

/* The next thing in d. whole can be NULL, and is with the tag and length. */
static bool
next(struct der *d, int *tag, struct der *in, struct der *whole)
{
	size_t n, at = 2;
	int more;

	if (d->n < 2 || (d->p[0] & 31) == 31)
		return false;
	n = d->p[1];
	if (n >= 128) {
		more = (int)(n & 127);
		if (more < 1 || more > 3 || d->n < 2 + (size_t)more)
			return false;
		for (n = 0; more > 0; more--)
			n = n << 8 | d->p[at++];
		if (n < 128 || (at > 3 && n >> 8 * (at - 3) == 0))
			return false;	/* could have been shorter */
	}
	if (n > d->n - at)
		return false;
	*tag = d->p[0];
	in->p = d->p + at;
	in->n = n;
	if (whole != NULL) {
		whole->p = d->p;
		whole->n = at + n;
	}
	d->p += at + n;
	d->n -= at + n;
	return true;
}

static bool
want(struct der *d, int tag, struct der *in)
{
	int got;

	return next(d, &got, in, NULL) && got == tag;
}

/* If the next one has that tag, take it. */
static bool
maybe(struct der *d, int tag, struct der *in)
{
	return d->n > 0 && d->p[0] == tag && want(d, tag, in);
}

static bool
equal(struct der a, struct der b)
{
	return a.n == b.n && memcmp(a.p, b.p, a.n) == 0;
}

static bool
is(struct der d, const char *bytes, size_t n)
{
	return d.n == n && memcmp(d.p, bytes, n) == 0;
}
#define IS(d, text) is(d, text, sizeof(text) - 1)

/* ---- Reading one ---- */

struct cert {
	uint8_t *all;
	size_t all_n;
	struct der signed_part, sig, issuer, subject, names, limits;
	int64_t from, to;
	struct public_key key;
	enum sig_kind sig_kind;
	int sig_hash;			/* 0: one we don't know */
	int version, deep;		/* deep is -1 without a limit */
	bool ca, uses, may_sign, may_certify, for_servers, strange;
};

static int
two(const uint8_t *p)
{
	return is_digit(p[0]) && is_digit(p[1]) ? (p[0] - '0') * 10 + p[1] -
	    '0' : -10000;
}

static bool
read_time(struct der *d, int64_t *to)
{
	static const int before[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243,
	    273, 304, 334 };
	struct der t;
	int tag, year, month, day, h, m, s, y;

	if (!next(d, &tag, &t, NULL))
		return false;
	if (tag == UTC_TIME && t.n == 13) {
		year = two(t.p);
		year += year < 50 ? 2000 : 1900;
		t.p += 2;
	} else if (tag == TIME && t.n == 15) {
		year = two(t.p) * 100 + two(t.p + 2);
		t.p += 4;
	} else
		return false;
	month = two(t.p);
	day = two(t.p + 2);
	h = two(t.p + 4);
	m = two(t.p + 6);
	s = two(t.p + 8);
	if (year < 1900 || month < 1 || month > 12 || day < 1 || day > 31 ||
	    h < 0 || h > 23 || m < 0 || m > 59 || s < 0 || s > 59 ||
	    t.p[10] != 'Z')
		return false;
	y = year - (month < 3);
	*to = (int64_t)(year - 1970) * 365 + (y / 4 - y / 100 + y / 400) -
	    (1969 / 4 - 1969 / 100 + 1969 / 400) + before[month - 1] + day - 1;
	*to = ((*to * 24 + h) * 60 + m) * 60 + s;
	return true;
}

#define RSA_OID "\x2a\x86\x48\x86\xf7\x0d\x01\x01"
#define SHA_OID "\x60\x86\x48\x01\x65\x03\x04\x02"

static void
read_sig_kind(struct cert *c, struct der d)
{
	/* What comes with RSA-PSS is always the same but for the hash. */
	static const char pss[] = "\x30\x34\xa0\x0f\x30\x0d\x06\x09" SHA_OID
	    "?\x05\0\xa1\x1c\x30\x1a\x06\x09" RSA_OID "\x08\x30\x0d\x06\x09"
	    SHA_OID "?\x05\0\xa2\x03\x02\x01?";
	static const int sizes[3] = { SHA256, SHA384, SHA512 };
	struct der oid;
	char like[sizeof(pss)];
	int k;

	if (!want(&d, OBJECT, &oid))
		return;
	if (oid.n == 9 && memcmp(oid.p, RSA_OID, 8) == 0 && oid.p[8] >= 11 &&
	    oid.p[8] <= 13) {
		c->sig_kind = SIG_PKCS1;
		if (IS(d, "\x05\0"))
			c->sig_hash = sizes[oid.p[8] - 11];
	} else if (oid.n == 8 && memcmp(oid.p, "\x2a\x86\x48\xce\x3d\x04\x03",
	    7) == 0 && oid.p[7] >= 2 && oid.p[7] <= 4) {
		c->sig_kind = SIG_ECDSA;
		if (d.n == 0)
			c->sig_hash = sizes[oid.p[7] - 2];
	} else if (IS(oid, RSA_OID "\x0a")) {
		c->sig_kind = SIG_PSS;
		for (k = 0; k < 3; k++) {
			memcpy(like, pss, sizeof(pss));
			like[16] = like[46] = (char)(k + 1);
			like[sizeof(pss) - 2] = (char)sizes[k];
			if (is(d, like, sizeof(pss) - 1))
				c->sig_hash = sizes[k];
		}
	}
}

static bool
read_key(struct cert *c, struct der d)
{
	struct der about, oid, curve, bits, in, n, e;

	if (!want(&d, SEQUENCE, &about) || !want(&about, OBJECT, &oid) ||
	    !want(&d, BIT_STRING, &bits) || d.n != 0 || bits.n < 1 ||
	    bits.p[0] != 0)
		return false;
	bits.p++;
	bits.n--;
	if (IS(oid, RSA_OID "\x01")) {
		if (!want(&bits, SEQUENCE, &in) || bits.n != 0 ||
		    !want(&in, INTEGER, &n) || !want(&in, INTEGER, &e) ||
		    in.n != 0 || n.n == 0 || n.p[0] > 127 || e.n == 0 ||
		    e.p[0] > 127)
			return false;
		c->key = (struct public_key){ KEY_RSA, n.p, e.p, n.n, e.n };
	} else if (IS(oid, "\x2a\x86\x48\xce\x3d\x02\x01") &&
	    want(&about, OBJECT, &curve)) {
		c->key = (struct public_key){ .a = bits.p, .a_n = bits.n };
		if (IS(curve, "\x2a\x86\x48\xce\x3d\x03\x01\x07"))
			c->key.kind = KEY_P256;
		else if (IS(curve, "\x2b\x81\x04\0\x22"))
			c->key.kind = KEY_P384;
	}
	return true;		/* others can't be used, but aren't broken */
}

/* The part of an extension after 2.5.29. False if it's broken */
static bool
read_extension(struct cert *c, int which, struct der d, bool *known)
{
	struct der in, v;
	size_t i;

	*known = true;
	switch (which) {
	case 15:			/* what the key is for */
		if (!want(&d, BIT_STRING, &in) || d.n != 0 || in.n < 1 ||
		    in.p[0] > 7)
			return false;
		c->uses = true;
		c->may_sign = in.n > 1 && (in.p[1] & 0x80) != 0;
		c->may_certify = in.n > 1 && (in.p[1] & 0x04) != 0;
		return true;
	case 17:			/* names */
		return want(&d, SEQUENCE, &c->names) && d.n == 0;
	case 19:			/* whether it's for certificates */
		if (!want(&d, SEQUENCE, &in) || d.n != 0)
			return false;
		if (maybe(&in, BOOLEAN, &v))
			c->ca = v.n == 1 && v.p[0] == 0xff;
		if (maybe(&in, INTEGER, &v)) {
			if (v.n == 0 || v.p[0] > 127)
				return false;
			for (c->deep = 0, i = 0; i < v.n; i++)
				c->deep = c->deep > 1000 ? 1000 : c->deep *
				    256 + v.p[i];
		}
		return in.n == 0;
	case 30:			/* which names it may certify */
		return want(&d, SEQUENCE, &c->limits) && d.n == 0;
	case 32:			/* policies, which nobody asks about */
		return true;
	case 37:			/* what else it's for */
		if (!want(&d, SEQUENCE, &in) || d.n != 0)
			return false;
		c->for_servers = false;
		while (in.n > 0) {
			if (!want(&in, OBJECT, &v))
				return false;
			if (IS(v, "\x2b\x06\x01\x05\x05\x07\x03\x01") ||
			    IS(v, "\x55\x1d\x25\0"))
				c->for_servers = true;
		}
		return true;
	}
	*known = false;
	return true;
}

static bool
read_extensions(struct cert *c, struct der all)
{
	uint64_t seen = 0;
	struct der d, one, oid, v;
	bool critical, known;

	if (!want(&all, SEQUENCE, &d) || all.n != 0)
		return false;
	while (d.n > 0) {
		critical = known = false;
		if (!want(&d, SEQUENCE, &one) || !want(&one, OBJECT, &oid))
			return false;
		if (maybe(&one, BOOLEAN, &v))
			critical = v.n != 1 || v.p[0] != 0;
		if (!want(&one, OCTETS, &v) || one.n != 0)
			return false;
		if (oid.n == 3 && oid.p[0] == 0x55 && oid.p[1] == 0x1d &&
		    oid.p[2] < 64) {
			if (seen >> oid.p[2] & 1)
				return false;
			seen |= (uint64_t)1 << oid.p[2];
			if (!read_extension(c, oid.p[2], v, &known))
				return false;
		}
		if (critical && !known)
			c->strange = true;
	}
	return true;
}

struct cert *
cert_read(const uint8_t *der, size_t n)
{
	struct cert *c = xcalloc(1, sizeof(*c));
	struct der all, in, tbs, v, alg, alg2, key;
	int tag;

	c->all = xmalloc(n + 1);
	c->all_n = n;
	memcpy(c->all, der, n);
	c->deep = -1;
	c->for_servers = true;
	all = (struct der){ c->all, n };
	if (!want(&all, SEQUENCE, &in) || all.n != 0 ||
	    !next(&in, &tag, &tbs, &c->signed_part) || tag != SEQUENCE ||
	    !want(&in, SEQUENCE, &alg) || !want(&in, BIT_STRING, &c->sig) ||
	    in.n != 0 || c->sig.n < 1 || c->sig.p[0] != 0)
		goto bad;
	c->sig.p++;
	c->sig.n--;
	if (maybe(&tbs, PART, &in)) {
		if (!want(&in, INTEGER, &v) || in.n != 0 || v.n != 1 ||
		    v.p[0] > 2)
			goto bad;
		c->version = v.p[0];
	}
	if (!want(&tbs, INTEGER, &v) || !want(&tbs, SEQUENCE, &alg2) ||
	    !equal(alg, alg2) || !want(&tbs, SEQUENCE, &c->issuer) ||
	    !want(&tbs, SEQUENCE, &in) || !read_time(&in, &c->from) ||
	    !read_time(&in, &c->to) || in.n != 0 ||
	    !want(&tbs, SEQUENCE, &c->subject) || !want(&tbs, SEQUENCE, &key) ||
	    !read_key(c, key))
		goto bad;
	read_sig_kind(c, alg);
	maybe(&tbs, PLAIN + 1, &v);
	maybe(&tbs, PLAIN + 2, &v);
	if (maybe(&tbs, PART + 3, &in) && (c->version != 2 ||
	    !read_extensions(c, in)))
		goto bad;
	if (tbs.n == 0)
		return c;
bad:
	cert_free(c);
	return NULL;
}

void
cert_free(struct cert *c)
{
	if (c != NULL) {
		free(c->all);
		free(c);
	}
}

const struct public_key *
cert_key(const struct cert *c)
{
	return &c->key;
}

/* ---- Those that the system trusts ---- */

static struct cert **trusted;
static int trusted_n;
static bool looked;			/* for what the system trusts */

static int
base64(int c)
{
	return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' +
	    26 : is_digit(c) ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 :
	    -1;
}

int
cert_trust(const char *pem, size_t n)
{
	static const char begin[] = "-----BEGIN CERTIFICATE-----";
	const char *p = pem, *end = pem + n;
	int found = 0;

	while (p < end && (p = memmem(p, (size_t)(end - p), begin,
	    sizeof(begin) - 1)) != NULL) {
		struct buf b = { 0 };
		struct cert *c;
		uint32_t v = 0;
		int bits = 0, k;

		for (p += sizeof(begin) - 1; p < end && *p != '-'; p++) {
			if ((k = base64(*p)) < 0)
				continue;
			v = v << 6 | (uint32_t)k;
			bits += 6;
			if (bits >= 8) {
				bits -= 8;
				buf_char(&b, (char)(v >> bits));
			}
		}
		c = b.n > 0 ? cert_read((uint8_t *)b.p, b.n) : NULL;
		buf_free(&b);
		if (c == NULL)
			continue;
		trusted = xrealloc(trusted, (size_t)(trusted_n + 1) *
		    sizeof(*trusted));
		trusted[trusted_n++] = c;
		found++;
	}
	return found;
}

static int
trust_file(const char *path)
{
	struct buf b = { 0 };
	char part[16384];
	FILE *f = fopen(path, "re");
	size_t n;
	int found;

	if (f == NULL)
		return 0;
	while (b.n < FILE_MOST && (n = fread(part, 1, sizeof(part), f)) > 0)
		buf_add(&b, part, n);
	fclose(f);
	found = b.n > 0 ? cert_trust(b.p, b.n) : 0;
	buf_free(&b);
	return found;
}

static void
trust_system(void)
{
	/* bryairBSD and FreeBSD have the first, and Linux often one of the
	 * others. If there's none, each has a file of its own. */
	static const char *const files[] = { "/etc/ssl/cert.pem",
	    "/etc/ssl/certs/ca-certificates.crt",
	    "/etc/pki/tls/certs/ca-bundle.crt" };
	const char *own = getenv("SSL_CERT_FILE"), *dir =
	    getenv("SSL_CERT_DIR");
	struct dirent *e;
	DIR *d;
	int i;

	if (own != NULL && *own != '\0') {
		trust_file(own);
		return;
	}
	for (i = 0; i < COUNT(files); i++)
		if (trust_file(files[i]) > 0)
			return;
	if (dir == NULL || *dir == '\0')
		dir = "/etc/ssl/certs";
	d = opendir(dir);
	while (d != NULL && (e = readdir(d)) != NULL) {
		char *path = xprintf("%s/%s", dir, e->d_name);

		if (e->d_name[0] != '.')
			trust_file(path);
		free(path);
	}
	if (d != NULL)
		closedir(d);
}

/* ---- Names ---- */

/* 4 or 16 bytes, or 0 if the host is a name */
static size_t
address_of(const char *host, uint8_t *to)
{
	return inet_pton(AF_INET, host, to) == 1 ? 4 : inet_pton(AF_INET6,
	    host, to) == 1 ? 16 : 0;
}

static bool
text_ends(const uint8_t *p, size_t n, struct der with)
{
	size_t i;

	if (with.n > n)
		return false;
	for (i = 0; i < with.n; i++)
		if (lower(p[n - with.n + i]) != lower(with.p[i]))
			return false;
	return true;
}

static bool
name_fits(struct der name, const char *host, size_t n)
{
	const char *dot;

	if (name.n > 2 && name.p[0] == '*' && name.p[1] == '.') {
		/* The star is for one part, and not for a whole top domain. */
		if (memchr(name.p + 2, '.', name.n - 2) == NULL ||
		    (dot = memchr(host, '.', n)) == NULL || dot == host)
			return false;
		n -= (size_t)(dot - host);
		host = dot;
		name.p++;
		name.n--;
	}
	return name.n == n && n > 0 && text_ends((const uint8_t *)host, n,
	    name);
}

static bool
host_fits(const struct cert *c, const char *host)
{
	struct der d = c->names, name;
	uint8_t address[16];
	size_t n = strlen(host), size = address_of(host, address);
	int tag;

	if (n > 0 && host[n - 1] == '.')
		n--;
	while (next(&d, &tag, &name, NULL)) {
		if (size > 0 ? tag == PLAIN + 7 && name.n == size &&
		    memcmp(name.p, address, size) == 0 :
		    tag == PLAIN + 2 && name_fits(name, host, n))
			return true;
	}
	return false;
}

/* Whether a name is within a limit of the same kind */
static bool
within(int tag, struct der name, struct der limit)
{
	size_t i;

	if (tag == PLAIN + 2) {
		if (limit.n > 0 && limit.p[0] == '.') {
			limit.p++;
			limit.n--;
		}
		return limit.n == 0 || (text_ends(name.p, name.n, limit) &&
		    (name.n == limit.n || name.p[name.n - limit.n - 1] ==
		    '.'));
	}
	if (tag == PLAIN + 7) {
		if (limit.n != 2 * name.n)
			return false;
		for (i = 0; i < name.n; i++)
			if ((name.p[i] ^ limit.p[i]) & limit.p[name.n + i])
				return false;
		return true;
	}
	return limit.n <= name.n && memcmp(name.p, limit.p, limit.n) == 0;
}

/* One name against the list of what's allowed (or not) */
static bool
name_listed(struct der list, int tag, struct der name, bool *any)
{
	struct der one, limit, in;
	int got;

	*any = false;
	while (list.n > 0) {
		if (!want(&list, SEQUENCE, &one) || !next(&one, &got, &limit,
		    NULL))
			return false;
		if (got != tag)
			continue;
		if (tag == PART + 4) {
			if (!want(&limit, SEQUENCE, &in))
				return false;
			limit = in;
		}
		*any = true;
		if (within(tag, name, limit))
			return true;
	}
	return false;
}

/* What c's names have to do with the limits of one above it. Only what matters
 * for a server is looked at: names, addresses, and whose it is. */
static bool
limits_allow(const struct cert *above, const struct cert *c)
{
	struct der d = above->limits, only = { 0 }, never = { 0 }, names =
	    c->names, name = c->subject;
	int tag = PART + 4;
	bool any;

	if (above->limits.p == NULL)
		return true;
	maybe(&d, PART, &only);
	maybe(&d, PART + 1, &never);
	if (d.n != 0)
		return false;
	do {
		if (tag != PLAIN + 2 && tag != PLAIN + 7 && (tag != PART + 4 ||
		    name.n == 0))
			continue;
		if (name_listed(never, tag, name, &any))
			return false;
		if (!name_listed(only, tag, name, &any) && any)
			return false;
	} while (next(&names, &tag, &name, NULL));
	return names.n == 0;
}

/* ---- The way to one that's trusted ---- */

struct way {
	struct cert *const *all;
	int n, tries;
	int64_t now;
	const struct cert *at[DEEP];
	const char *why;		/* the best reason so far */
};

static bool
signed_by(struct way *w, const struct cert *c, const struct cert *by)
{
	uint8_t digest[HASH_MOST];

	if (c->sig_hash == 0 || w->tries >= TRIES)
		return false;
	w->tries++;
	hash_of(c->sig_hash, c->signed_part.p, c->signed_part.n, digest);
	return signature_fits(&by->key, c->sig_kind, c->sig_hash, digest,
	    c->sig.p, c->sig.n);
}

static const char *
bad_time(const struct way *w, const struct cert *c)
{
	return w->now < c->from ? "its certificate isn't valid yet, or this "
	    "computer's clock is wrong" : w->now > c->to ?
	    "its certificate has expired" : NULL;
}

/* Whether by may certify the one at depth - 1, which has depth - 1 others
 * between itself and the server's */
static bool
may_certify(struct way *w, const struct cert *by, int depth, bool root)
{
	int i, between = 0;

	if (by->strange || (by->uses && !by->may_certify) || !by->for_servers)
		return false;
	/* Very old ones can't say what they are. That's fine for a root. */
	if (!by->ca && !(root && by->version < 2))
		return false;
	for (i = 1; i < depth; i++)
		between += !equal(w->at[i]->issuer, w->at[i]->subject);
	if (by->deep >= 0 && between > by->deep)
		return false;
	if (bad_time(w, by) != NULL) {
		w->why = "a certificate it needs isn't valid at this time";
		return false;
	}
	if (!limits_allow(by, w->at[0])) {
		w->why = "its certificate comes from somebody who may not give "
		    "one to it";
		return false;
	}
	return true;
}

static bool
find_way(struct way *w, int depth)
{
	const struct cert *c = w->at[depth - 1], *by;
	int i, k;

	for (i = 0; i < trusted_n; i++) {
		by = trusted[i];
		if (by->all_n == c->all_n && memcmp(by->all, c->all,
		    c->all_n) == 0)
			return true;
		if (equal(by->subject, c->issuer) && may_certify(w, by, depth,
		    true) && signed_by(w, c, by))
			return true;
	}
	for (i = 1; i < w->n && depth < DEEP; i++) {
		by = w->all[i];
		if (!equal(by->subject, c->issuer))
			continue;
		for (k = 0; k < depth && w->at[k] != by; k++)
			;
		if (k < depth || !may_certify(w, by, depth, false) ||
		    !signed_by(w, c, by))
			continue;
		w->at[depth] = by;
		if (find_way(w, depth + 1))
			return true;
	}
	return false;
}

const char *
cert_check(struct cert *const *all, int n, const char *host, int64_t now)
{
	struct way w = { .all = all, .n = n, .now = now };
	const struct cert *c;
	const char *bad;

	if (n < 1)
		return "it has no certificate";
	if (!looked)
		trust_system();
	looked = true;
	c = w.at[0] = all[0];
	if (c->strange || !c->for_servers || (c->uses && !c->may_sign))
		return "its certificate isn't for web pages";
	if (!host_fits(c, host))
		return "its certificate is for another name";
	if ((bad = bad_time(&w, c)) != NULL)
		return bad;
	if (find_way(&w, 1))
		return NULL;
	if (w.why != NULL)
		return w.why;
	if (trusted_n == 0)
		return "this system has no list of whom to trust "
		    "(/etc/ssl/cert.pem)";
	return equal(c->issuer, c->subject) ? "it made its certificate itself" :
	    "its certificate comes from somebody this system doesn't trust";
}
