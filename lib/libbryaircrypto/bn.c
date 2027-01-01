/* SPDX-License-Identifier: 0BSD */
/* Numbers, and what went wrong */
#include <ctype.h>
#include <string.h>

#include "own.h"

enum { M = BIG_MOST };

/* ---- Mistakes ---- */

static _Thread_local unsigned long mistakes[8];
static _Thread_local int mistakes_n;

int
wrong(int library, int reason)
{
	if (mistakes_n == 8)
		memmove(mistakes, mistakes + 1, sizeof(mistakes[0]) * (size_t)--mistakes_n);
	mistakes[mistakes_n++] = (unsigned long)library << 8 | (unsigned long)reason;
	return 0;
}

unsigned long
ERR_peek_error(void)
{
	return mistakes_n > 0 ? mistakes[0] : 0;
}

unsigned long
ERR_peek_last_error(void)
{
	return mistakes_n > 0 ? mistakes[mistakes_n - 1] : 0;
}

unsigned long
ERR_get_error(void)
{
	unsigned long e = ERR_peek_error();

	if (mistakes_n > 0)
		memmove(mistakes, mistakes + 1, sizeof(mistakes[0]) * (size_t)--mistakes_n);
	return e;
}

unsigned long
ERR_get_error_line_data(const char **file, int *line, const char **data, int *flags)
{
	if (file)
		*file = "libbryaircrypto";
	if (line)
		*line = 0;
	if (data)
		*data = "";
	if (flags)
		*flags = 0;
	return ERR_get_error();
}

const char *
ERR_reason_error_string(unsigned long e)
{
	static const char *const all[] = { "unknown mistake", "no password",
	    "wrong password", "no key in there", "the key can't be read",
	    "that isn't supported", "a value can't be right", "no memory left" };
	size_t i = (size_t)ERR_GET_REASON(e);

	return e == 0 ? NULL : all[i < sizeof(all) / sizeof(all[0]) ? i : 0];
}

void
ERR_error_string_n(unsigned long e, char *buf, size_t n)
{
	const char *what = ERR_reason_error_string(e);

	snprintf(buf, n, "error:%04lx:%s", e, what ? what : "none");
}

char *
ERR_error_string(unsigned long e, char *buf)
{
	static char own[256];

	if (!buf)
		buf = own;
	ERR_error_string_n(e, buf, sizeof(own));
	return buf;
}

/* ---- The library itself ---- */

int
OPENSSL_init_crypto(uint64_t what, const OPENSSL_INIT_SETTINGS *s)
{
	(void)what;
	(void)s;
	return 1;
}

const char *
OpenSSL_version(int what)
{
	(void)what;
	return OPENSSL_VERSION_TEXT;
}

unsigned long
OpenSSL_version_num(void)
{
	return OPENSSL_VERSION_NUMBER;
}

/* All of the random numbers come from the system, which needs nobody's help. */
int
RAND_bytes(unsigned char *p, int n)
{
	if (n < 0)
		return 0;
	random_bytes(p, (size_t)n);
	return 1;
}

int
RAND_poll(void)
{
	return 1;
}

int
RAND_status(void)
{
	return 1;
}

void
RAND_seed(const void *p, int n)
{
	(void)p;
	(void)n;
}

/* ---- Numbers ---- */

BIGNUM *
BN_new(void)
{
	BIGNUM *a = calloc(1, sizeof(*a));

	if (!a)
		wrong(ERR_LIB_OTHER, EVP_R_NO_MEMORY);
	return a;
}

/* Nobody knows what was a secret, so all of them are wiped. */
void
BN_clear_free(BIGNUM *a)
{
	if (a)
		wipe(a, sizeof(*a));
	free(a);
}

void
BN_free(BIGNUM *a)
{
	BN_clear_free(a);
}

BIGNUM *
BN_copy(BIGNUM *to, const BIGNUM *a)
{
	if (to != a)
		*to = *a;
	return to;
}

BIGNUM *
BN_dup(const BIGNUM *a)
{
	BIGNUM *to = a ? BN_new() : NULL;

	return to ? BN_copy(to, a) : NULL;
}

/* A place to take numbers from: they're freed with it. */
struct bn_ctx {
	BIGNUM *all[32];
	int n, starts[16], starts_n;
};

BN_CTX *
BN_CTX_new(void)
{
	return calloc(1, sizeof(BN_CTX));
}

void
BN_CTX_free(BN_CTX *c)
{
	int i;

	for (i = 0; c && i < 32; i++)
		BN_clear_free(c->all[i]);
	free(c);
}

void
BN_CTX_start(BN_CTX *c)
{
	if (c->starts_n < 16)
		c->starts[c->starts_n++] = c->n;
}

void
BN_CTX_end(BN_CTX *c)
{
	if (c->starts_n > 0)
		c->n = c->starts[--c->starts_n];
}

BIGNUM *
BN_CTX_get(BN_CTX *c)
{
	BIGNUM *a;

	if (c->n == 32 || (!c->all[c->n] && !(c->all[c->n] = BN_new())))
		return NULL;
	a = c->all[c->n++];
	memset(a, 0, sizeof(*a));
	return a;
}

void
BN_set_flags(BIGNUM *a, int flags)
{
	(void)a;		/* They only ask for what's done anyway. */
	(void)flags;
}

const BIGNUM *
BN_value_one(void)
{
	static const BIGNUM one = { .v = { 1 } };

	return &one;
}

int
BN_set_word(BIGNUM *a, unsigned long w)
{
	memset(a, 0, sizeof(*a));
	a->v[0] = w;
	return 1;
}

/* r = a + b, but for what's too much */
static int
add(BIGNUM *r, const BIGNUM *a, const BIGNUM *b, bool b_minus)
{
	BIGNUM t;
	bool minus = a->minus, fine = true;

	if (a->minus == b_minus) {
		fine = !big_add(t.v, a->v, b->v, M);
	} else if (big_less(a->v, b->v, M)) {
		big_sub(t.v, b->v, a->v, M);
		minus = b_minus;
	} else {
		big_sub(t.v, a->v, b->v, M);
	}
	t.minus = minus && !big_is_zero(t.v, M);
	*r = t;
	wipe(&t, sizeof(t));
	return fine ? 1 : wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
}

int
BN_add(BIGNUM *r, const BIGNUM *a, const BIGNUM *b)
{
	return add(r, a, b, b->minus);
}

int
BN_sub(BIGNUM *r, const BIGNUM *a, const BIGNUM *b)
{
	return add(r, a, b, !b->minus);
}

int
BN_add_word(BIGNUM *a, unsigned long w)
{
	BIGNUM b = { .v = { w } };

	return BN_add(a, a, &b);
}

static int
parts(const BIGNUM *a)
{
	return (big_bits(a->v, M) + 63) / 64;
}

unsigned long
BN_mod_word(const BIGNUM *a, unsigned long w)
{
	return w ? big_small_rest(a->v, M, w) : (unsigned long)-1;
}

/* The rest has the sign of a. Without times, only the sizes can be noticed. */
int
BN_div(BIGNUM *times, BIGNUM *rest, const BIGNUM *a, const BIGNUM *by, BN_CTX *c)
{
	BIGNUM t = { .minus = false }, r = { .minus = a->minus };
	uint64_t less[M], out;
	int i, k, a_n = parts(a), n = parts(by);

	(void)c;
	if (n == 0)
		return wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
	if (!times) {
		big_rest(r.v, a->v, a_n, by->v, n);
	} else {
		for (i = a_n * 64 - 1; i >= 0; i--) {
			out = r.v[n - 1] >> 63;
			for (k = n - 1; k > 0; k--)
				r.v[k] = r.v[k] << 1 | r.v[k - 1] >> 63;
			r.v[0] = r.v[0] << 1 | (a->v[i / 64] >> i % 64 & 1);
			if (big_sub(less, r.v, by->v, n) <= out) {
				memcpy(r.v, less, (size_t)n * 8);
				t.v[i / 64] |= 1ull << i % 64;
			}
		}
		t.minus = a->minus != by->minus && !big_is_zero(t.v, M);
		*times = t;
	}
	if (big_is_zero(r.v, M))
		r.minus = false;
	if (rest)
		*rest = r;
	wipe(&t, sizeof(t));
	wipe(&r, sizeof(r));
	return 1;
}

int
BN_lshift(BIGNUM *r, const BIGNUM *a, int n)
{
	BIGNUM t = { .minus = a->minus };
	int i, by = n / 64, bits = n % 64;

	if (n < 0 || big_bits(a->v, M) + n > M * 64)
		return wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
	for (i = M - 1; i >= by; i--)
		t.v[i] = a->v[i - by] << bits |
		    (bits && i > by ? a->v[i - by - 1] >> (64 - bits) : 0);
	*r = t;
	return 1;
}

int
BN_rshift(BIGNUM *r, const BIGNUM *a, int n)
{
	BIGNUM t = { .minus = a->minus };
	int i, by = n / 64, bits = n % 64;

	if (n < 0)
		return wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
	for (i = 0; i + by < M; i++)
		t.v[i] = a->v[i + by] >> bits |
		    (bits && i + by + 1 < M ? a->v[i + by + 1] << (64 - bits) : 0);
	*r = t;
	return 1;
}

int
BN_cmp(const BIGNUM *a, const BIGNUM *b)
{
	int less = big_less(a->v, b->v, M), more = big_less(b->v, a->v, M);

	if (a->minus != b->minus)
		return a->minus ? -1 : 1;
	return a->minus ? less - more : more - less;
}

int
BN_num_bits(const BIGNUM *a)
{
	return big_bits(a->v, M);
}

int
BN_is_bit_set(const BIGNUM *a, int n)
{
	return n >= 0 && n < M * 64 && (a->v[n / 64] >> n % 64 & 1);
}

int
BN_set_bit(BIGNUM *a, int n)
{
	if (n < 0 || n >= M * 64)
		return 0;
	a->v[n / 64] |= 1ull << n % 64;
	return 1;
}

int
BN_is_negative(const BIGNUM *a)
{
	return a->minus;
}

int
BN_is_one(const BIGNUM *a)
{
	return !a->minus && big_same(a->v, BN_value_one()->v, M);
}

BIGNUM *
BN_bin2bn(const unsigned char *p, int n, BIGNUM *r)
{
	BIGNUM *to = r;

	if (n < 0 || (!to && !(to = BN_new())))
		return NULL;
	to->minus = false;
	if (big_read(to->v, M, p, (size_t)n))
		return to;
	wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
	if (to != r)
		BN_free(to);
	return NULL;
}

int
BN_bn2bin(const BIGNUM *a, unsigned char *p)
{
	int n = BN_num_bytes(a);

	big_write(a->v, M, p, (size_t)n);
	return n;
}

bool
bn_bytes(const BIGNUM *a, uint8_t *p, size_t n)
{
	return !a->minus && big_write(a->v, M, p, n);
}

/* How many digits there were */
int
BN_hex2bn(BIGNUM **a, const char *s)
{
	BIGNUM t = { .minus = s[0] == '-' };
	int i, n;

	s += t.minus;
	for (n = 0; isxdigit((unsigned char)s[n]); n++)
		;
	if (n == 0 || n > M * 16)
		return 0;
	for (i = 0; i < n; i++) {
		int c = tolower((unsigned char)s[n - 1 - i]);

		t.v[i / 16] |= (uint64_t)(c <= '9' ? c - '0' : c - 'a' + 10) <<
		    i % 16 * 4;
	}
	if (big_is_zero(t.v, M))
		t.minus = false;
	n += s[-t.minus] == '-';
	if (a) {
		if (!*a && !(*a = BN_new()))
			return 0;
		**a = t;
	}
	return n;
}

char *
BN_bn2hex(const BIGNUM *a)
{
	int n = BN_num_bytes(a) * 2, i;
	char *s, *p;

	if (!(s = p = malloc((size_t)n + 4)))
		return NULL;
	if (a->minus)
		*p++ = '-';
	if (n == 0)
		*p++ = '0';
	for (i = n - 1; i >= 0; i--)
		*p++ = "0123456789ABCDEF"[a->v[i / 16] >> i % 16 * 4 & 15];
	*p = '\0';
	return s;
}

int
BN_print_fp(FILE *f, const BIGNUM *a)
{
	char *s = BN_bn2hex(a), *p = s;
	int fine;

	if (!s)
		return 0;
	if (*p == '-')
		putc(*p++, f);
	p += *p == '0' && p[1];
	fine = fputs(p, f) >= 0;
	free(s);
	return fine;
}

/* top: how many of the highest bits have to be set, but one. bottom: be odd */
int
BN_rand(BIGNUM *r, int bits, int top, int bottom)
{
	int n = (bits + 63) / 64;

	memset(r, 0, sizeof(*r));
	if (bits < 0 || bits > M * 64 || (bits < 2 && top > 0))
		return wrong(ERR_LIB_OTHER, EVP_R_BAD_VALUE);
	if (bits == 0)
		return 1;
	random_bytes(r->v, (size_t)n * 8);
	if (bits % 64)
		r->v[n - 1] &= ~0ull >> (64 - bits % 64);
	if (top >= 0)
		BN_set_bit(r, bits - 1);
	if (top > 0)
		BN_set_bit(r, bits - 2);
	if (bottom)
		r->v[0] |= 1;
	return 1;
}

int
BN_is_prime_ex(const BIGNUM *a, int checks, BN_CTX *c, BN_GENCB *cb)
{
	(void)checks;
	(void)c;
	(void)cb;
	return !a->minus && parts(a) > 0 && big_is_prime(a->v, parts(a));
}
