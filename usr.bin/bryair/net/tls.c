/* SPDX-License-Identifier: 0BSD */
/* TLS 1.3 from RFC 8446, and 1.2 from RFC 5246 with only what's still safe:
 * a fresh secret for each connection, and ciphers that notice changes. No
 * connection is continued with an older one's secrets, and we have no
 * certificate of our own. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "base.h"
#include "cert.h"
#include "tls.h"

enum {
	PART_MOST = 16384,		/* bytes in a record */
	RECORD_MOST = 5 + PART_MOST + 256,
	MESSAGE_MOST = 256 * 1024,
	CERTS_MOST = 16,
	DULL_MOST = 200,		/* records without anything to read */
};

enum { CHANGE_CIPHER = 20, ALERT, HANDSHAKE, DATA };

enum {
	CLIENT_HELLO = 1, SERVER_HELLO = 2, NEW_TICKET = 4,
	ENCRYPTED_EXTENSIONS = 8, CERTIFICATE = 11, SERVER_KEY = 12,
	CERTIFICATE_REQUEST = 13, HELLO_DONE = 14, CERTIFICATE_VERIFY = 15,
	CLIENT_KEY = 16, FINISHED = 20, KEY_UPDATE = 24, MESSAGE_HASH = 254,
};

enum {
	SERVER_NAME = 0, GROUPS = 10, POINTS = 11, SIGNATURES = 13, ALPN = 16,
	EXTENDED_SECRET = 23, VERSIONS = 43, COOKIE = 44, KEY_SHARE = 51,
	RENEGOTIATION = 0xff01,
};

/* What's told to the other side when it did something wrong */
enum {
	UNEXPECTED = 10, BAD_RECORD = 20, OVERFLOW = 22, HANDSHAKE_FAILED = 40,
	BAD_CERTIFICATE = 42, UNKNOWN_CA = 48, ILLEGAL = 47, DECODE = 50,
	DECRYPT = 51, OLD_VERSION = 70, NOT_ASKED = 110,
};

struct suite {
	uint16_t number;
	enum cipher cipher;
	int hash;
	bool new, rsa;			/* new: for TLS 1.3 */
};

static const struct suite suites[] = {
	{ 0x1301, AES_128_GCM, SHA256, true, false },
	{ 0x1302, AES_256_GCM, SHA384, true, false },
	{ 0x1303, CHACHA20_POLY1305, SHA256, true, false },
	{ 0xc02b, AES_128_GCM, SHA256, false, false },
	{ 0xc02f, AES_128_GCM, SHA256, false, true },
	{ 0xc02c, AES_256_GCM, SHA384, false, false },
	{ 0xc030, AES_256_GCM, SHA384, false, true },
	{ 0xcca9, CHACHA20_POLY1305, SHA256, false, false },
	{ 0xcca8, CHACHA20_POLY1305, SHA256, false, true },
};

/* What signatures can be made with. key is for TLS 1.3, where the curve is a
 * part of it; KEY_NONE is one that only certificates and TLS 1.2 may have. */
static const struct scheme {
	uint16_t number;
	enum sig_kind kind;
	int hash;
	enum key_kind key;
} schemes[] = {
	{ 0x0403, SIG_ECDSA, SHA256, KEY_P256 },
	{ 0x0503, SIG_ECDSA, SHA384, KEY_P384 },
	{ 0x0804, SIG_PSS, SHA256, KEY_RSA },
	{ 0x0805, SIG_PSS, SHA384, KEY_RSA },
	{ 0x0806, SIG_PSS, SHA512, KEY_RSA },
	{ 0x0401, SIG_PKCS1, SHA256, KEY_NONE },
	{ 0x0501, SIG_PKCS1, SHA384, KEY_NONE },
	{ 0x0601, SIG_PKCS1, SHA512, KEY_NONE },
};

/* One direction */
struct flow {
	bool on;
	struct aead aead;
	uint8_t iv[12], secret[HASH_MOST];
	uint64_t n;			/* records so far */
};

struct tls {
	struct tls_way way;
	void *with;
	char host[256];
	const char *error;
	char text[96];
	bool unsafe, open, ended, broken, dry, offer_h2, h2;

	const struct suite *suite;
	bool new;			/* TLS 1.3 */
	uint8_t ours[32], theirs[32], session[32];
	struct exchange exchange;
	struct buf heard;		/* until it's clear which hash */
	struct hash so_far;
	struct flow in, out;
	struct cert *certs[CERTS_MOST];
	int certs_n;
	bool asked;			/* for a certificate of ours */

	uint8_t raw[2 * RECORD_MOST];
	size_t from, to;		/* in raw */
	uint8_t *data;			/* decrypted, also in raw */
	size_t data_n;
	struct buf message;		/* the handshake's, maybe in parts */
	size_t message_at;
	int dull;
	uint8_t box[RECORD_MOST];	/* to send */
};

/* ---- Reading what's in a message ---- */

struct bytes {
	const uint8_t *p;
	size_t n;
	bool bad;			/* there wasn't enough */
};

static uint32_t
get(struct bytes *b, int size)
{
	uint32_t v = 0;

	if (b->n < (size_t)size) {
		b->bad = true;
		b->n = 0;
		return 0;
	}
	b->n -= (size_t)size;
	while (size-- > 0)
		v = v << 8 | *b->p++;
	return v;
}

static struct bytes
get_bytes(struct bytes *b, size_t n)
{
	struct bytes r = { b->p, n, false };

	if (b->bad || b->n < n) {
		b->bad = r.bad = true;
		b->n = r.n = 0;
		return r;
	}
	b->p += n;
	b->n -= n;
	return r;
}

/* As many as the first size bytes say */
static struct bytes
get_part(struct bytes *b, int size)
{
	size_t n = get(b, size);

	return get_bytes(b, n);
}

static bool
all_read(const struct bytes *b)
{
	return !b->bad && b->n == 0;
}

/* ---- Writing one ---- */

static void
put(struct buf *b, uint32_t v, int size)
{
	while (size-- > 0)
		buf_char(b, (char)(v >> 8 * size));
}

/* A part that starts with its size. Returns where, for end(). */
static size_t
begin(struct buf *b, int size)
{
	put(b, 0, size);
	return b->n;
}

static void
end(struct buf *b, size_t from, int size)
{
	size_t n = b->n - from;
	int i;

	for (i = 1; i <= size; i++, n >>= 8)
		b->p[from - (size_t)i] = (char)n;
}

/* ---- Records ---- */

static bool send_record(struct tls *t, int type, const uint8_t *p, size_t n);

/* It's over. The first reason is the one that counts. */
static bool
fail(struct tls *t, int alert, const char *why)
{
	uint8_t a[2] = { 2, (uint8_t)alert };

	if (!t->broken) {
		t->broken = true;
		t->error = why;
		if (alert != 0)
			send_record(t, ALERT, a, 2);
	}
	return false;
}

static void
nonce_of(const struct flow *f, uint8_t nonce[12])
{
	int i;

	memcpy(nonce, f->iv, 12);
	for (i = 0; i < 8; i++)
		nonce[11 - i] ^= (uint8_t)(f->n >> 8 * i);
}

/* What TLS 1.2 has checked besides what's encrypted */
static void
also_old(const struct flow *f, int type, size_t n, uint8_t also[13])
{
	int i;

	for (i = 0; i < 8; i++)
		also[i] = (uint8_t)(f->n >> 8 * (7 - i));
	also[8] = (uint8_t)type;
	also[9] = also[10] = 3;
	also[11] = (uint8_t)(n >> 8);
	also[12] = (uint8_t)n;
}

/* n is at most PART_MOST. */
static bool
send_record(struct tls *t, int type, const uint8_t *p, size_t n)
{
	struct flow *f = &t->out;
	uint8_t *b = t->box, nonce[12], also[13];
	size_t size = n, before = 0;

	b[0] = (uint8_t)type;
	b[1] = b[2] = 3;
	if (type == CHANGE_CIPHER || !f->on) {
		if (n > 0)
			memcpy(b + 5, p, n);
	} else {
		nonce_of(f, nonce);
		if (t->new) {
			memcpy(b + 5, p, n);
			b[5 + n] = (uint8_t)type;
			b[0] = DATA;
			size = n + 1 + TAG;
			b[3] = (uint8_t)(size >> 8);
			b[4] = (uint8_t)size;
			aead_seal(&f->aead, nonce, b, 5, b + 5, n + 1, b + 5);
		} else {
			also_old(f, type, n, also);
			if (f->aead.kind != CHACHA20_POLY1305) {
				/* A part of the nonce is sent along. */
				before = 8;
				memcpy(nonce + 4, also, 8);
				memcpy(b + 5, also, 8);
			}
			aead_seal(&f->aead, nonce, also, 13, p, n, b + 5 +
			    before);
			size = before + n + TAG;
		}
		f->n++;
	}
	b[3] = (uint8_t)(size >> 8);
	b[4] = (uint8_t)size;
	if (!t->way.send(t->with, b, 5 + size)) {
		t->broken = true;
		return false;
	}
	return true;
}

static bool
raw_get(struct tls *t, size_t n)
{
	ssize_t k;

	if (t->from + n > sizeof(t->raw)) {
		memmove(t->raw, t->raw + t->from, t->to - t->from);
		t->to -= t->from;
		t->from = 0;
	}
	while (t->to - t->from < n) {
		k = t->way.get(t->with, t->raw + t->to, sizeof(t->raw) - t->to);
		if (k == TLS_NOTHING && t->open) {
			t->dry = true;
			t->dull--;
			return false;
		}
		if (k <= 0) {
			/* Many just hang up, without a word. */
			if (k == 0 && t->open && t->to == t->from)
				t->ended = true;
			else
				t->broken = true;
			return false;
		}
		t->to += (size_t)k;
	}
	return true;
}

static bool
heard_alert(struct tls *t, const uint8_t *p, size_t n)
{
	static const struct { int number; const char *text; } known[] = {
		{ 40, "it can't agree with us on how to encrypt" },
		{ 47, "it says something we sent isn't allowed" },
		{ 50, "it couldn't read what we sent" },
		{ 51, "it couldn't decrypt what we sent" },
		{ 70, "it doesn't know this version of encryption" },
		{ 71, "it wants another kind of encryption" },
		{ 80, "something went wrong there" },
		{ 112, "it doesn't know that name" },
		{ 116, "it wants a certificate from us" },
	};
	int i;

	if (n != 2)
		return fail(t, DECODE, "it sent something broken");
	if (p[1] == 0) {
		t->ended = true;
		if (!t->open)
			return fail(t, 0, "it hung up");
		return false;
	}
	/* 1 was a warning, and 90 is that somebody there stopped it. */
	if (p[1] == 90 || (!t->new && p[0] == 1))
		return true;
	for (i = 0; i < COUNT(known); i++)
		if (known[i].number == p[1])
			return fail(t, 0, known[i].text);
	snprintf(t->text, sizeof(t->text), "it stopped with the number %d",
	    p[1]);
	return fail(t, 0, t->text);
}

/* The next record with something in it, decrypted where it is */
static bool
get_record(struct tls *t, int *type, uint8_t **p, size_t *n)
{
	struct flow *f = &t->in;
	uint8_t nonce[12], also[13], *r;
	size_t size, start;

	if (t->broken || t->ended)
		return false;
	for (;;) {
		if (++t->dull > DULL_MOST)
			return fail(t, UNEXPECTED, "it sends only nonsense");
		if (!raw_get(t, 5))
			return false;
		r = t->raw + t->from;
		size = (size_t)r[3] << 8 | r[4];
		if (r[0] < CHANGE_CIPHER || r[0] > DATA || r[1] != 3)
			return fail(t, UNEXPECTED,
			    "it doesn't speak this kind of encryption");
		if (size > PART_MOST + 256 || (!f->on && size > PART_MOST))
			return fail(t, OVERFLOW, "it sent something broken");
		if (!raw_get(t, 5 + size))
			return false;
		r = t->raw + t->from;
		t->from += 5 + size;
		*type = r[0];
		*p = r + 5;
		*n = size;
		if (*type == CHANGE_CIPHER) {
			if (size != 1 || r[5] != 1 || t->open)
				return fail(t, UNEXPECTED,
				    "it sent something broken");
			if (t->suite != NULL && !t->new)
				return true;
			continue;	/* only there to look like 1.2 */
		}
		if (!f->on) {
			if (*type == DATA)
				return fail(t, UNEXPECTED,
				    "it sent something without encrypting it");
		} else if (t->new) {
			if (*type != DATA)
				return fail(t, UNEXPECTED,
				    "it sent something without encrypting it");
			nonce_of(f, nonce);
			if (!aead_open(&f->aead, nonce, r, 5, r + 5, size, r +
			    5))
				return fail(t, BAD_RECORD, "something was "
				    "changed on the way");
			f->n++;
			for (size -= TAG; size > 0 && r[5 + size - 1] == 0; )
				size--;
			if (size == 0 || size > PART_MOST + 1)
				return fail(t, size == 0 ? UNEXPECTED :
				    OVERFLOW, "it sent something broken");
			*n = size - 1;
			*type = r[5 + size - 1];
			if (*type < ALERT || *type > DATA)
				return fail(t, UNEXPECTED,
				    "it sent something broken");
		} else {
			start = f->aead.kind == CHACHA20_POLY1305 ? 0 : 8;
			if (size < start + TAG)
				return fail(t, BAD_RECORD,
				    "it sent something broken");
			*n = size - start - TAG;
			if (*n > PART_MOST)
				return fail(t, OVERFLOW,
				    "it sent something broken");
			nonce_of(f, nonce);
			if (start > 0)
				memcpy(nonce + 4, r + 5, 8);
			also_old(f, *type, *n, also);
			*p = r + 5 + start;
			if (!aead_open(&f->aead, nonce, also, 13, *p, *n + TAG,
			    *p))
				return fail(t, BAD_RECORD, "something was "
				    "changed on the way");
			f->n++;
		}
		if (*type == ALERT) {
			if (!heard_alert(t, *p, *n))
				return false;
			continue;
		}
		if (*n == 0) {
			if (*type != DATA)
				return fail(t, UNEXPECTED,
				    "it sent something broken");
			continue;
		}
		return true;
	}
}

/* ---- Messages ---- */

static bool
part_left(const struct tls *t)
{
	return t->message.n > t->message_at;
}

/* If there's a whole one, take it. It stays there until the next is read. */
static bool
take_message(struct tls *t, int *type, struct bytes *whole)
{
	size_t have = t->message.n - t->message_at, n;
	const uint8_t *p;

	if (have < 4)
		return false;
	p = (const uint8_t *)t->message.p + t->message_at;
	n = 4 + ((size_t)p[1] << 16 | (size_t)p[2] << 8 | p[3]);
	if (n > MESSAGE_MOST) {
		fail(t, ILLEGAL, "it sends too much");
		return false;
	}
	if (have < n)
		return false;
	*type = p[0];
	*whole = (struct bytes){ p, n, false };
	t->message_at += n;
	return true;
}

static void
add_message(struct tls *t, const uint8_t *p, size_t n)
{
	size_t left = t->message.n - t->message_at;

	if (t->message_at > 0) {
		memmove(t->message.p, t->message.p + t->message_at, left);
		t->message.n = left;
		t->message_at = 0;
	}
	buf_add(&t->message, p, n);
}

static bool
get_message(struct tls *t, int *type, struct bytes *whole)
{
	uint8_t *p;
	size_t n;
	int kind;

	while (!take_message(t, type, whole)) {
		if (t->broken || !get_record(t, &kind, &p, &n))
			return false;
		if (kind != HANDSHAKE)
			return fail(t, UNEXPECTED,
			    "it sent something at the wrong time");
		add_message(t, p, n);
	}
	t->dull = 0;
	return true;
}

/* Get one that has to be this. body is without its type and size. */
static bool
want_message(struct tls *t, int type, struct bytes *whole, struct bytes *body)
{
	int got;

	if (!get_message(t, &got, whole))
		return false;
	if (got != type)
		return fail(t, UNEXPECTED,
		    "it sent something at the wrong time");
	*body = (struct bytes){ whole->p + 4, whole->n - 4, false };
	return true;
}

/* Both sides have to have seen the same messages. */
static void
note(struct tls *t, const void *p, size_t n)
{
	if (t->suite == NULL)
		buf_add(&t->heard, p, n);
	else
		hash_add(&t->so_far, p, n);
}

static size_t
hash_so_far(const struct tls *t, uint8_t *out)
{
	struct hash h = t->so_far;

	hash_end(&h, out);
	return (size_t)t->suite->hash;
}

static bool
send_message(struct tls *t, struct buf *b)
{
	const uint8_t *p = (const uint8_t *)b->p;
	size_t n, left = b->n;

	note(t, b->p, b->n);
	for (; left > 0; p += n, left -= n) {
		n = left < PART_MOST ? left : PART_MOST;
		if (!send_record(t, HANDSHAKE, p, n))
			return false;
	}
	return true;
}

/* ---- Secrets ---- */

/* HKDF-Expand-Label of TLS 1.3 */
static void
expand(int hash, const uint8_t *secret, const char *label, const uint8_t *with,
    size_t with_n, uint8_t *out, size_t n)
{
	uint8_t info[10 + 32 + HASH_MOST];
	size_t len = strlen(label), at = 0;

	info[at++] = (uint8_t)(n >> 8);
	info[at++] = (uint8_t)n;
	info[at++] = (uint8_t)(6 + len);
	memcpy(info + at, "tls13 ", 6);
	memcpy(info + at + 6, label, len);
	at += 6 + len;
	info[at++] = (uint8_t)with_n;
	if (with_n > 0)
		memcpy(info + at, with, with_n);
	hkdf_expand(hash, secret, info, at + with_n, out, n);
}

static size_t
key_size(const struct suite *s)
{
	return s->cipher == AES_128_GCM ? 16 : 32;
}

/* The keys that belong to a flow's secret */
static void
flow_start(const struct tls *t, struct flow *f)
{
	uint8_t key[32];

	expand(t->suite->hash, f->secret, "key", NULL, 0, key,
	    key_size(t->suite));
	expand(t->suite->hash, f->secret, "iv", NULL, 0, f->iv, 12);
	aead_start(&f->aead, t->suite->cipher, key);
	wipe(key, sizeof(key));
	f->n = 0;
	f->on = true;
}

static void
flow_next(const struct tls *t, struct flow *f)
{
	uint8_t s[HASH_MOST];
	size_t n = (size_t)t->suite->hash;

	expand(t->suite->hash, f->secret, "traffic upd", NULL, 0, s, n);
	memcpy(f->secret, s, n);
	wipe(s, sizeof(s));
	flow_start(t, f);
}

static void
finished_of(const struct tls *t, const uint8_t *secret, uint8_t *out)
{
	uint8_t key[HASH_MOST], seen[HASH_MOST];
	size_t n = hash_so_far(t, seen);
	struct hmac h;

	expand(t->suite->hash, secret, "finished", NULL, 0, key, n);
	hmac_start(&h, t->suite->hash, key, n);
	hmac_add(&h, seen, n);
	hmac_end(&h, out);
	wipe(key, sizeof(key));
}

/* TLS 1.2 makes secrets of any length from another, a label and two parts. */
static void
stretch(int hash, const uint8_t *secret, size_t secret_n, const char *label,
    const void *p, size_t p_n, const void *q, size_t q_n, uint8_t *out,
    size_t n)
{
	uint8_t a[HASH_MOST], part[HASH_MOST];
	size_t size = (size_t)hash, k;
	struct hmac h;
	bool first = true;

	for (; n > 0; out += k, n -= k) {
		hmac_start(&h, hash, secret, secret_n);
		if (first) {
			hmac_add(&h, label, strlen(label));
			hmac_add(&h, p, p_n);
			hmac_add(&h, q, q_n);
		} else
			hmac_add(&h, a, size);
		hmac_end(&h, a);
		first = false;
		hmac_start(&h, hash, secret, secret_n);
		hmac_add(&h, a, size);
		hmac_add(&h, label, strlen(label));
		hmac_add(&h, p, p_n);
		hmac_add(&h, q, q_n);
		hmac_end(&h, part);
		k = n < size ? n : size;
		memcpy(out, part, k);
	}
	wipe(a, sizeof(a));
	wipe(part, sizeof(part));
}

/* ---- Hello ---- */

static bool
say_hello(struct tls *t, struct bytes cookie)
{
	/* The one that's faster here comes first. */
	static const uint8_t fast[] = { 0, 3, 4, 7, 8, 1, 5, 6, 2 },
	    slow[] = { 2, 7, 8, 0, 3, 4, 1, 5, 6 };
	const uint8_t *order = aes_is_fast() ? fast : slow;
	struct buf b = { 0 };
	size_t whole, all, ext, in, name, i, n = strlen(t->host);
	bool ok;

	put(&b, CLIENT_HELLO, 1);
	whole = begin(&b, 3);
	put(&b, 0x0303, 2);
	buf_add(&b, t->ours, 32);
	put(&b, 32, 1);
	buf_add(&b, t->session, 32);
	in = begin(&b, 2);
	for (i = 0; i < sizeof(fast); i++)
		put(&b, suites[order[i]].number, 2);
	end(&b, in, 2);
	put(&b, 0x0100, 2);		/* no compression */
	all = begin(&b, 2);
	/* Only a name is sent, not an address. */
	if (n > 0 && strchr(t->host, ':') == NULL &&
	    strspn(t->host, "0123456789.") < n) {
		if (t->host[n - 1] == '.')
			n--;
		put(&b, SERVER_NAME, 2);
		ext = begin(&b, 2);
		in = begin(&b, 2);
		put(&b, 0, 1);
		name = begin(&b, 2);
		buf_add(&b, t->host, n);
		end(&b, name, 2);
		end(&b, in, 2);
		end(&b, ext, 2);
	}
	put(&b, GROUPS, 2);
	put(&b, 8, 2);
	put(&b, 6, 2);
	put(&b, X25519, 2);
	put(&b, P256, 2);
	put(&b, P384, 2);
	put(&b, POINTS, 2);
	put(&b, 2, 2);
	put(&b, 0x0100, 2);
	put(&b, SIGNATURES, 2);
	ext = begin(&b, 2);
	in = begin(&b, 2);
	for (i = 0; i < (size_t)COUNT(schemes); i++)
		put(&b, schemes[i].number, 2);
	end(&b, in, 2);
	end(&b, ext, 2);
	put(&b, ALPN, 2);
	ext = begin(&b, 2);
	in = begin(&b, 2);
	if (t->offer_h2) {
		put(&b, 2, 1);
		buf_str(&b, "h2");
	}
	put(&b, 8, 1);
	buf_str(&b, "http/1.1");
	end(&b, in, 2);
	end(&b, ext, 2);
	put(&b, EXTENDED_SECRET, 2);
	put(&b, 0, 2);
	put(&b, RENEGOTIATION, 2);
	put(&b, 1, 2);
	put(&b, 0, 1);
	put(&b, VERSIONS, 2);
	put(&b, 5, 2);
	put(&b, 4, 1);
	put(&b, 0x0304, 2);
	put(&b, 0x0303, 2);
	if (cookie.n > 0) {
		put(&b, COOKIE, 2);
		ext = begin(&b, 2);
		in = begin(&b, 2);
		buf_add(&b, cookie.p, cookie.n);
		end(&b, in, 2);
		end(&b, ext, 2);
	}
	put(&b, KEY_SHARE, 2);
	ext = begin(&b, 2);
	in = begin(&b, 2);
	put(&b, t->exchange.group, 2);
	put(&b, (uint32_t)t->exchange.open_n, 2);
	buf_add(&b, t->exchange.open, t->exchange.open_n);
	end(&b, in, 2);
	end(&b, ext, 2);
	end(&b, all, 2);
	end(&b, whole, 3);
	ok = send_message(t, &b);
	buf_free(&b);
	return ok;
}

struct hello {
	bool new, again, extended;
	uint16_t group;
	struct bytes share, cookie;
	const struct suite *suite;
};

/* What we'll speak: one of what we've said */
static bool
read_protocol(struct tls *t, struct bytes b)
{
	struct bytes list = get_part(&b, 2), one = get_part(&list, 1);

	if (list.bad || !all_read(&b) || !all_read(&list))
		return fail(t, DECODE, "it sent something broken");
	t->h2 = one.n == 2 && memcmp(one.p, "h2", 2) == 0;
	if (t->h2 ? !t->offer_h2 : one.n != 8 || memcmp(one.p, "http/1.1", 8)
	    != 0)
		return fail(t, ILLEGAL,
		    "it answered something that wasn't asked");
	return true;
}

static bool
read_hello(struct tls *t, struct bytes b, struct hello *h)
{
	static const char broken[] = "it sent something broken";
	uint8_t again[32];
	struct bytes random, session, all, e;
	uint32_t version, number;
	uint64_t seen = 0;
	int i;

	memset(h, 0, sizeof(*h));
	version = get(&b, 2);
	random = get_bytes(&b, 32);
	session = get_part(&b, 1);
	number = get(&b, 2);
	if (get(&b, 1) != 0 || b.bad)
		return fail(t, DECODE, broken);
	all = b.n > 0 ? get_part(&b, 2) : b;
	if (!all_read(&b))
		return fail(t, DECODE, broken);
	hash_of(SHA256, "HelloRetryRequest", 17, again);
	h->again = memcmp(random.p, again, 32) == 0;
	memcpy(t->theirs, random.p, 32);
	while (all.n > 0) {
		uint32_t which = get(&all, 2);

		e = get_part(&all, 2);
		if (all.bad)
			return fail(t, DECODE, broken);
		if (which < 64) {
			if (seen >> which & 1)
				return fail(t, ILLEGAL, broken);
			seen |= (uint64_t)1 << which;
		}
		switch (which) {
		case VERSIONS:
			version = get(&e, 2);
			h->new = version == 0x0304;
			if (!h->new || !all_read(&e))
				return fail(t, ILLEGAL, broken);
			break;
		case KEY_SHARE:
			h->group = (uint16_t)get(&e, 2);
			if (!h->again)
				h->share = get_part(&e, 2);
			if (!all_read(&e))
				return fail(t, DECODE, broken);
			break;
		case COOKIE:
			h->cookie = get_part(&e, 2);
			if (!all_read(&e) || h->cookie.n == 0)
				return fail(t, DECODE, broken);
			break;
		case EXTENDED_SECRET:
			h->extended = true;
			break;
		case RENEGOTIATION:
			if (e.n != 1 || e.p[0] != 0)
				return fail(t, HANDSHAKE_FAILED, broken);
			break;
		case SERVER_NAME:
		case POINTS:
			break;
		case ALPN:
			if (!read_protocol(t, e))
				return false;
			break;
		default:
			return fail(t, NOT_ASKED,
			    "it answered something that wasn't asked");
		}
	}
	if (version != 0x0304 && version != 0x0303)
		return fail(t, OLD_VERSION,
		    "it only has old encryption that isn't safe any more");
	if (h->new) {
		/* It gives back what we sent there. */
		if (session.n != 32 || memcmp(session.p, t->session, 32) != 0)
			return fail(t, ILLEGAL, broken);
	} else {
		if (h->again || (session.n == 32 && memcmp(session.p,
		    t->session, 32) == 0))
			return fail(t, ILLEGAL, broken);
		/* It would have said 1.3, so somebody changed what we sent. */
		if (memcmp(random.p + 24, "DOWNGRD", 7) == 0 &&
		    random.p[31] <= 1)
			return fail(t, ILLEGAL, "somebody on the way wants "
			    "weaker encryption");
	}
	for (i = 0; i < COUNT(suites); i++)
		if (suites[i].number == number && suites[i].new == h->new)
			h->suite = &suites[i];
	if (h->suite == NULL)
		return fail(t, ILLEGAL,
		    "it chose encryption that wasn't offered");
	return true;
}

/* From here on it's known what to encrypt with. */
static void
choose(struct tls *t, const struct hello *h)
{
	t->suite = h->suite;
	t->new = h->new;
	hash_start(&t->so_far, t->suite->hash);
	hash_add(&t->so_far, t->heard.p, t->heard.n);
	buf_free(&t->heard);
}

/* ---- Certificates ---- */

static bool
read_certs(struct tls *t, struct bytes b, bool new)
{
	struct bytes list, one, more;

	if (new && get(&b, 1) != 0)
		return fail(t, ILLEGAL, "it sent something broken");
	list = get_part(&b, 3);
	if (!all_read(&b))
		return fail(t, DECODE, "it sent something broken");
	while (list.n > 0) {
		one = get_part(&list, 3);
		if (new)
			more = get_part(&list, 2);
		else
			more = (struct bytes){ 0 };
		if (list.bad || more.bad)
			return fail(t, DECODE, "it sent something broken");
		if (t->certs_n == CERTS_MOST)
			continue;
		t->certs[t->certs_n] = cert_read(one.p, one.n);
		if (t->certs[t->certs_n] != NULL)
			t->certs_n++;
		else if (t->certs_n == 0) {
			t->unsafe = true;
			return fail(t, BAD_CERTIFICATE,
			    "its certificate is broken");
		}
	}
	return true;
}

static bool
check_certs(struct tls *t)
{
	const char *why = cert_check(t->certs, t->certs_n, t->host,
	    (int64_t)time(NULL));

	if (why == NULL)
		return true;
	t->unsafe = true;
	return fail(t, UNKNOWN_CA, why);
}

/* Whether what's in p and q was signed with the certificate's key */
static bool
check_signature(struct tls *t, struct bytes b, const void *p, size_t p_n,
    const void *q, size_t q_n)
{
	const struct public_key *key = cert_key(t->certs[0]);
	const struct scheme *s = NULL;
	uint8_t digest[HASH_MOST];
	uint32_t number = get(&b, 2);
	struct bytes sig = get_part(&b, 2);
	struct hash h;
	int i;

	if (!all_read(&b))
		return fail(t, DECODE, "it sent something broken");
	for (i = 0; i < COUNT(schemes); i++)
		if (schemes[i].number == number)
			s = &schemes[i];
	if (s == NULL || (t->new && s->key != key->kind))
		return fail(t, ILLEGAL, "its signature isn't of a kind that's "
		    "allowed");
	hash_start(&h, s->hash);
	hash_add(&h, p, p_n);
	hash_add(&h, q, q_n);
	hash_end(&h, digest);
	if (!signature_fits(key, s->kind, s->hash, digest, sig.p, sig.n)) {
		t->unsafe = true;
		return fail(t, DECRYPT, "it can't prove that the certificate "
		    "is its own");
	}
	return true;
}

/* ---- TLS 1.3 ---- */

/* The next stage: what was before, and something new */
static void
next_stage(const struct tls *t, uint8_t *secret, const uint8_t *with,
    size_t with_n)
{
	uint8_t none[HASH_MOST], salt[HASH_MOST];
	size_t n = (size_t)t->suite->hash;

	hash_of(t->suite->hash, "", 0, none);
	expand(t->suite->hash, secret, "derived", none, n, salt, n);
	hkdf_extract(t->suite->hash, salt, n, with, with_n, secret);
	wipe(salt, sizeof(salt));
}

static bool
connect_new(struct tls *t, struct hello *h)
{
	static const uint8_t zero[HASH_MOST];
	uint8_t secret[HASH_MOST], shared[48], seen[HASH_MOST], sum[HASH_MOST],
	    signed_part[64 + 34 + HASH_MOST], next_out[HASH_MOST],
	    next_in[HASH_MOST];
	int hash = t->suite->hash, type;
	size_t n = (size_t)hash, k;
	struct bytes m, b, all, one;
	struct buf out = { 0 };
	bool ok = false;

	if (h->group != t->exchange.group)
		return fail(t, ILLEGAL, "it sent something broken");
	k = exchange_end(&t->exchange, h->share.p, h->share.n, shared);
	if (k == 0)
		return fail(t, ILLEGAL, "it sent something broken");
	if (part_left(t))
		return fail(t, UNEXPECTED, "it sent something broken");
	hkdf_extract(hash, zero, n, zero, n, secret);
	next_stage(t, secret, shared, k);
	wipe(shared, sizeof(shared));
	hash_so_far(t, seen);
	expand(hash, secret, "c hs traffic", seen, n, t->out.secret, n);
	expand(hash, secret, "s hs traffic", seen, n, t->in.secret, n);
	next_stage(t, secret, zero, n);
	flow_start(t, &t->in);

	if (!want_message(t, ENCRYPTED_EXTENSIONS, &m, &b))
		goto end;
	all = get_part(&b, 2);
	while (all.n > 0) {
		k = get(&all, 2);
		one = get_part(&all, 2);
		if (k == ALPN && !read_protocol(t, one))
			goto end;
		if (k != SERVER_NAME && k != GROUPS && k != ALPN) {
			fail(t, NOT_ASKED,
			    "it answered something that wasn't asked");
			goto end;
		}
	}
	if (all.bad || !all_read(&b)) {
		fail(t, DECODE, "it sent something broken");
		goto end;
	}
	note(t, m.p, m.n);
	if (!get_message(t, &type, &m))
		goto end;
	if (type == CERTIFICATE_REQUEST) {
		b = (struct bytes){ m.p + 4, m.n - 4, false };
		if (get_part(&b, 1).n != 0 || b.bad) {
			fail(t, DECODE, "it sent something broken");
			goto end;
		}
		t->asked = true;
		note(t, m.p, m.n);
		if (!get_message(t, &type, &m))
			goto end;
	}
	if (type != CERTIFICATE) {
		fail(t, UNEXPECTED, "it sent something at the wrong time");
		goto end;
	}
	b = (struct bytes){ m.p + 4, m.n - 4, false };
	if (!read_certs(t, b, true) || !check_certs(t))
		goto end;
	note(t, m.p, m.n);

	if (!want_message(t, CERTIFICATE_VERIFY, &m, &b))
		goto end;
	memset(signed_part, ' ', 64);
	memcpy(signed_part + 64, "TLS 1.3, server CertificateVerify", 34);
	hash_so_far(t, signed_part + 98);
	if (!check_signature(t, b, signed_part, 98 + n, NULL, 0))
		goto end;
	note(t, m.p, m.n);

	finished_of(t, t->in.secret, sum);
	if (!want_message(t, FINISHED, &m, &b))
		goto end;
	if (b.n != n || !same_secret(b.p, sum, n)) {
		fail(t, DECRYPT, "something was changed on the way");
		goto end;
	}
	if (part_left(t)) {
		fail(t, UNEXPECTED, "it sent something broken");
		goto end;
	}
	note(t, m.p, m.n);
	hash_so_far(t, seen);
	expand(hash, secret, "c ap traffic", seen, n, next_out, n);
	expand(hash, secret, "s ap traffic", seen, n, next_in, n);

	/* Our turn */
	if (!send_record(t, CHANGE_CIPHER, (const uint8_t *)"\1", 1))
		goto end;
	flow_start(t, &t->out);
	if (t->asked) {
		buf_add(&out, "\x0b\0\0\4\0\0\0\0", 8);
		if (!send_message(t, &out))
			goto end;
		out.n = 0;
	}
	finished_of(t, t->out.secret, sum);
	put(&out, FINISHED, 1);
	put(&out, (uint32_t)n, 3);
	buf_add(&out, sum, n);
	if (!send_message(t, &out))
		goto end;
	memcpy(t->out.secret, next_out, n);
	memcpy(t->in.secret, next_in, n);
	flow_start(t, &t->out);
	flow_start(t, &t->in);
	ok = true;
end:
	buf_free(&out);
	wipe(secret, sizeof(secret));
	wipe(next_in, sizeof(next_in));
	wipe(next_out, sizeof(next_out));
	return ok;
}

/* ---- TLS 1.2 ---- */

static bool
connect_old(struct tls *t, const struct hello *h)
{
	uint8_t shared[48], secret[48], seen[HASH_MOST], keys[2 * 32 + 2 * 12],
	    sum[12], randoms[64], *r;
	int hash = t->suite->hash, type;
	size_t n, k, key_n = key_size(t->suite), iv_n = t->suite->cipher ==
	    CHACHA20_POLY1305 ? 12 : 4;
	const struct public_key *key;
	struct buf out = { 0 };
	struct bytes m, b, about, point;
	bool ok = false;

	memcpy(randoms, t->ours, 32);
	memcpy(randoms + 32, t->theirs, 32);
	if (!want_message(t, CERTIFICATE, &m, &b))
		return false;
	note(t, m.p, m.n);
	if (!read_certs(t, b, false) || !check_certs(t))
		return false;
	key = cert_key(t->certs[0]);
	if ((key->kind == KEY_RSA) != t->suite->rsa)
		return fail(t, ILLEGAL, "its certificate doesn't fit the "
		    "encryption it chose");

	if (!want_message(t, SERVER_KEY, &m, &b))
		return false;
	note(t, m.p, m.n);
	about = b;
	if (get(&b, 1) != 3)
		return fail(t, ILLEGAL, "it sent something broken");
	k = get(&b, 2);
	point = get_part(&b, 1);
	if (b.bad || (k != X25519 && k != P256 && k != P384))
		return fail(t, ILLEGAL, "it sent something broken");
	about.n -= b.n;
	if (!check_signature(t, b, randoms, 64, about.p, about.n))
		return false;
	if (k != t->exchange.group)
		exchange_start(&t->exchange, (enum group)k);
	n = exchange_end(&t->exchange, point.p, point.n, shared);
	if (n == 0)
		return fail(t, ILLEGAL, "it sent something broken");

	if (!get_message(t, &type, &m))
		goto end;
	note(t, m.p, m.n);
	if (type == CERTIFICATE_REQUEST) {
		t->asked = true;
		if (!get_message(t, &type, &m))
			goto end;
		note(t, m.p, m.n);
	}
	if (type != HELLO_DONE || m.n != 4 || part_left(t)) {
		fail(t, UNEXPECTED, "it sent something at the wrong time");
		goto end;
	}

	if (t->asked) {
		buf_add(&out, "\x0b\0\0\3\0\0\0", 7);
		if (!send_message(t, &out))
			goto end;
		out.n = 0;
	}
	put(&out, CLIENT_KEY, 1);
	put(&out, (uint32_t)t->exchange.open_n + 1, 3);
	put(&out, (uint32_t)t->exchange.open_n, 1);
	buf_add(&out, t->exchange.open, t->exchange.open_n);
	if (!send_message(t, &out))
		goto end;
	if (h->extended) {
		k = hash_so_far(t, seen);
		stretch(hash, shared, n, "extended master secret", seen, k,
		    NULL, 0, secret, 48);
	} else
		stretch(hash, shared, n, "master secret", randoms, 64, NULL, 0,
		    secret, 48);
	stretch(hash, secret, 48, "key expansion", t->theirs, 32, t->ours, 32,
	    keys, 2 * key_n + 2 * iv_n);
	aead_start(&t->out.aead, t->suite->cipher, keys);
	aead_start(&t->in.aead, t->suite->cipher, keys + key_n);
	memcpy(t->out.iv, keys + 2 * key_n, iv_n);
	memcpy(t->in.iv, keys + 2 * key_n + iv_n, iv_n);

	if (!send_record(t, CHANGE_CIPHER, (const uint8_t *)"\1", 1))
		goto end;
	t->out.on = true;
	k = hash_so_far(t, seen);
	stretch(hash, secret, 48, "client finished", seen, k, NULL, 0, sum,
	    12);
	out.n = 0;
	put(&out, FINISHED, 1);
	put(&out, 12, 3);
	buf_add(&out, sum, 12);
	if (!send_message(t, &out))
		goto end;

	/* A ticket for next time can come before it's encrypted. */
	for (;;) {
		if (!get_record(t, &type, &r, &k))
			goto end;
		if (type == CHANGE_CIPHER)
			break;
		if (type != HANDSHAKE) {
			fail(t, UNEXPECTED,
			    "it sent something at the wrong time");
			goto end;
		}
		add_message(t, r, k);
		while (take_message(t, &type, &m)) {
			if (type != NEW_TICKET) {
				fail(t, UNEXPECTED,
				    "it sent something at the wrong time");
				goto end;
			}
			note(t, m.p, m.n);
		}
		if (t->broken)
			goto end;
	}
	if (part_left(t)) {
		fail(t, UNEXPECTED, "it sent something broken");
		goto end;
	}
	t->in.on = true;
	k = hash_so_far(t, seen);
	stretch(hash, secret, 48, "server finished", seen, k, NULL, 0, sum,
	    12);
	if (!want_message(t, FINISHED, &m, &b))
		goto end;
	if (b.n != 12 || !same_secret(b.p, sum, 12) || part_left(t)) {
		fail(t, DECRYPT, "something was changed on the way");
		goto end;
	}
	ok = true;
end:
	buf_free(&out);
	wipe(shared, sizeof(shared));
	wipe(secret, sizeof(secret));
	wipe(keys, sizeof(keys));
	return ok;
}

/* ---- For net.c ---- */

struct tls *
tls_new(const char *host, const struct tls_way *way)
{
	struct tls *t = xcalloc(1, sizeof(*t));

	t->way = *way;
	snprintf(t->host, sizeof(t->host), "%s", host);
	return t;
}

void
tls_offer_h2(struct tls *t)
{
	t->offer_h2 = true;
}

bool
tls_took_h2(const struct tls *t)
{
	return t->h2;
}

void
tls_use(struct tls *t, const struct tls_way *way)
{
	t->way = *way;
}

bool
tls_connect(struct tls *t, void *with)
{
	uint8_t sum[4 + HASH_MOST];
	struct bytes m, b, none = { 0 };
	const struct suite *before;
	struct hello h;
	bool ok;

	t->with = with;
	random_bytes(t->ours, 32);
	random_bytes(t->session, 32);
	exchange_start(&t->exchange, X25519);
	if (!say_hello(t, none) || !want_message(t, SERVER_HELLO, &m, &b) ||
	    !read_hello(t, b, &h))
		return false;
	choose(t, &h);
	if (h.again) {
		/* It wants another curve, or to see that we're there. */
		if ((h.group != 0 && h.group != P256 && h.group != P384) ||
		    (h.group == 0 && h.cookie.n == 0) || part_left(t))
			return fail(t, ILLEGAL, "it sent something broken");
		hash_so_far(t, sum + 4);
		sum[0] = MESSAGE_HASH;
		sum[1] = sum[2] = 0;
		sum[3] = (uint8_t)t->suite->hash;
		hash_start(&t->so_far, t->suite->hash);
		note(t, sum, 4 + (size_t)t->suite->hash);
		note(t, m.p, m.n);
		if (h.group != 0)
			exchange_start(&t->exchange, (enum group)h.group);
		before = h.suite;
		if (!send_record(t, CHANGE_CIPHER, (const uint8_t *)"\1", 1) ||
		    !say_hello(t, h.cookie) ||
		    !want_message(t, SERVER_HELLO, &m, &b) ||
		    !read_hello(t, b, &h))
			return false;
		if (h.again || !h.new || h.suite != before)
			return fail(t, ILLEGAL, "it sent something broken");
	}
	note(t, m.p, m.n);
	ok = t->new ? connect_new(t, &h) : connect_old(t, &h);
	wipe(t->exchange.secret, sizeof(t->exchange.secret));
	while (t->certs_n > 0)
		cert_free(t->certs[--t->certs_n]);
	t->open = ok;
	t->dull = 0;
	return ok;
}

/* What can still come later */
static bool
late_message(struct tls *t, int type, struct bytes m)
{
	uint8_t answer[5] = { KEY_UPDATE, 0, 0, 1, 0 };

	if (!t->new) {
		/* It may ask to start over, and we may not want to. */
		if (type == 0 && m.n == 4)
			return true;
	} else if (type == NEW_TICKET)
		return true;
	else if (type == KEY_UPDATE) {
		if (m.n != 5 || m.p[4] > 1 || part_left(t))
			return fail(t, ILLEGAL, "it sent something broken");
		flow_next(t, &t->in);
		if (m.p[4] == 1) {
			if (!send_record(t, HANDSHAKE, answer, 5))
				return false;
			flow_next(t, &t->out);
		}
		return true;
	}
	return fail(t, UNEXPECTED, "it sent something at the wrong time");
}

static ssize_t
read_data(struct tls *t, void *with, void *to, size_t n, bool once)
{
	struct bytes m;
	uint8_t *p;
	size_t k;
	int type;

	t->with = with;
	while (t->data_n == 0) {
		t->dry = false;
		if (!t->open || !get_record(t, &type, &p, &k))
			return t->dry && !t->broken ? TLS_NOTHING : t->ended && !t->broken ? 0 : -1;
		if (type == HANDSHAKE) {
			add_message(t, p, k);
			while (take_message(t, &type, &m))
				if (!late_message(t, type, m))
					return -1;
			if (t->broken)
				return -1;
			if (once)
				return TLS_NOTHING;
		} else if (type != DATA || part_left(t)) {
			fail(t, UNEXPECTED,
			    "it sent something at the wrong time");
			return -1;
		} else {
			t->data = p;
			t->data_n = k;
			t->dull = 0;
			if (once && k == 0)
				return TLS_NOTHING;
		}
	}
	k = n < t->data_n ? n : t->data_n;
	memcpy(to, t->data, k);
	t->data += k;
	t->data_n -= k;
	return (ssize_t)k;
}

ssize_t
tls_read(struct tls *t, void *with, void *to, size_t n)
{
	return read_data(t, with, to, n, false);
}

ssize_t
tls_some(struct tls *t, void *with, void *to, size_t n)
{
	return read_data(t, with, to, n, true);
}

bool
tls_more(const struct tls *t)
{
	return t->data_n > 0 || t->to > t->from;
}

bool
tls_write(struct tls *t, void *with, const void *p, size_t n)
{
	const uint8_t *at = p;
	size_t k;

	t->with = with;
	if (!t->open || t->broken)
		return false;
	for (; n > 0; at += k, n -= k) {
		k = n < PART_MOST ? n : PART_MOST;
		if (!send_record(t, DATA, at, k))
			return false;
	}
	return true;
}

const char *
tls_error(const struct tls *t, bool *unsafe)
{
	*unsafe = t->unsafe;
	return t->error;
}

void
tls_free(struct tls *t)
{
	if (t == NULL)
		return;
	while (t->certs_n > 0)
		cert_free(t->certs[--t->certs_n]);
	buf_free(&t->heard);
	buf_free(&t->message);
	wipe(t, sizeof(*t));
	free(t);
}
