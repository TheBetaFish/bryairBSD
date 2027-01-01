/* SPDX-License-Identifier: 0BSD */
/* After "Unix crypt using SHA-256 and SHA-512" by Ulrich Drepper, which is in the
 * public domain. The names A, B, P and S are from there. */
#include "password.h"
#include "crypto.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

enum { SALT_MOST = 16, USUAL = 5000, FEWEST = 1000, MOST = 999999999 };
enum { TEXT_MOST = 86 };	/* 64 bytes as letters */

struct stored {
	int size;		/* of the hash */
	unsigned long rounds;
	const char *salt, *text;
	size_t salt_n;
};

static const char letters[] =
    "./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

static bool
take_apart(const char *p, struct stored *s)
{
	char *end;

	if (strncmp(p, "$5$", 3) != 0 && strncmp(p, "$6$", 3) != 0)
		return false;
	s->size = p[1] == '5' ? SHA256 : SHA512;
	s->rounds = USUAL;
	p += 3;
	if (strncmp(p, "rounds=", 7) == 0) {
		p += 7;
		if (!isdigit((unsigned char)*p))
			return false;
		s->rounds = strtoul(p, &end, 10);
		if (*end != '$' || s->rounds < FEWEST || s->rounds > MOST)
			return false;
		p = end + 1;
	}
	s->salt = p;
	s->salt_n = strcspn(p, "$");
	s->text = p + s->salt_n + 1;
	return s->salt_n <= SALT_MOST && p[s->salt_n] == '$' &&
	    strlen(s->text) == (s->size == SHA512 ? TEXT_MOST : 43) &&
	    strspn(s->text, letters) == strlen(s->text);
}

/* The hash h again and again, until it's n bytes */
static void
add_filled(struct hash *to, const uint8_t *h, size_t size, size_t n)
{
	for (; n > size; n -= size)
		hash_add(to, h, size);
	hash_add(to, h, n);
}

static void
fill(uint8_t *to, const uint8_t *h, size_t size, size_t n)
{
	size_t i;

	for (i = 0; i < n; i++)
		to[i] = h[i % size];
}

/* Three bytes are four letters, the lowest bits first. */
static char *
as_letters(char *to, unsigned high, unsigned middle, unsigned low, int n)
{
	unsigned bits = high << 16 | middle << 8 | low;

	for (; n > 0; n--, bits >>= 6)
		*to++ = letters[bits & 63];
	return to;
}

/* The bytes are written in an order of their own. */
static void
write_down(const uint8_t *h, int size, char *to)
{
	int third = size / 3, i, a = 0, b = third, c = 2 * third, was;

	for (i = 0; i < third; i++) {
		to = as_letters(to, h[a], h[b], h[c], 4);
		was = a;
		if (size == SHA512) {
			a = b + 1;
			b = c + 1;
			c = was + 1;
		} else {
			a = c + 1;
			c = b + 1;
			b = was + 1;
		}
	}
	if (size == SHA512)
		as_letters(to, 0, 0, h[63], 2);
	else
		as_letters(to, 0, h[31], h[30], 3);
}

static void
work_out(const char *key, size_t key_n, const struct stored *s, char *text)
{
	uint8_t a[HASH_MOST], b[HASH_MOST], p[PASSWORD_MOST],
	    salt[SALT_MOST];
	size_t size = (size_t)s->size, i;
	struct hash h;

	hash_start(&h, s->size);
	hash_add(&h, key, key_n);
	hash_add(&h, s->salt, s->salt_n);
	hash_add(&h, key, key_n);
	hash_end(&h, b);

	hash_start(&h, s->size);
	hash_add(&h, key, key_n);
	hash_add(&h, s->salt, s->salt_n);
	add_filled(&h, b, size, key_n);
	for (i = key_n; i > 0; i >>= 1)
		if (i & 1)
			hash_add(&h, b, size);
		else
			hash_add(&h, key, key_n);
	hash_end(&h, a);

	hash_start(&h, s->size);
	for (i = 0; i < key_n; i++)
		hash_add(&h, key, key_n);
	hash_end(&h, b);
	fill(p, b, size, key_n);

	hash_start(&h, s->size);
	for (i = 0; i < 16 + (size_t)a[0]; i++)
		hash_add(&h, s->salt, s->salt_n);
	hash_end(&h, b);
	fill(salt, b, size, s->salt_n);

	/* So that trying out many passwords takes long */
	for (i = 0; i < s->rounds; i++) {
		hash_start(&h, s->size);
		if (i & 1)
			hash_add(&h, p, key_n);
		else
			hash_add(&h, a, size);
		if (i % 3 != 0)
			hash_add(&h, salt, s->salt_n);
		if (i % 7 != 0)
			hash_add(&h, p, key_n);
		if (i & 1)
			hash_add(&h, a, size);
		else
			hash_add(&h, p, key_n);
		hash_end(&h, a);
	}
	write_down(a, s->size, text);
	wipe(a, sizeof(a));
	wipe(b, sizeof(b));
	wipe(p, sizeof(p));
	wipe(salt, sizeof(salt));
}

void
password_make(const char *given, char stored[PASSWORD_STORED])
{
	struct stored s = { .size = SHA512, .rounds = USUAL,
	    .salt = stored + 3, .salt_n = SALT_MOST };
	uint8_t random[SALT_MOST];
	char *p = stored;
	size_t i;

	random_bytes(random, sizeof(random));
	*p++ = '$';
	*p++ = '6';
	*p++ = '$';
	for (i = 0; i < SALT_MOST; i++)
		*p++ = letters[random[i] & 63];
	*p++ = '$';
	p[TEXT_MOST] = '\0';
	work_out(given, strlen(given), &s, p);
}

bool
password_known(const char *stored)
{
	struct stored s;

	return take_apart(stored, &s);
}

bool
password_fits(const char *given, const char *stored)
{
	size_t n = strlen(given);
	char text[TEXT_MOST + 2];
	struct stored s;
	bool fits;

	if (n > PASSWORD_MOST || !take_apart(stored, &s))
		return false;
	work_out(given, n, &s, text);
	fits = same_secret(text, s.text, strlen(s.text));
	wipe(text, sizeof(text));
	return fits;
}
