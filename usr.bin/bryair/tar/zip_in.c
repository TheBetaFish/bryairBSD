/* SPDX-License-Identifier: 0BSD */
/* Reading zip files, from PKWARE's APPNOTE, and WinZip's page about its encryption. All
 * that's known about the files is at the end, so that is where it starts. */
#include <stdlib.h>
#include <time.h>

#include <lzma.h>

#include "archive.h"
#include "../net/crypto.h"

enum { STORE = 0, DEFLATE = 8, DEFLATE64 = 9, BZIP = 12, LZMA = 14, ZSTD_OLD = 20,
    ZSTD = 93, XZ = 95, AES_SEALED = 99 };

struct member {
	uint64_t at, packed, size;
	uint32_t crc;
	uint16_t flags, method, made, date, time;
	uint32_t how;			/* Permissions, and more */
	size_t name, name_size, extra_size;	/* In list; extra comes after */
	size_t comment_size;
};

struct zip {
	uint64_t offset;		/* Of something in front of it */
	uint8_t *list;
	struct member *m;
	size_t count, next;
	struct member *now;
	struct in *data;
	uint32_t crc;
	uint64_t done;
	bool no_crc, checked;
};

/* ---- Passwords ---- */

struct old_keys {
	uint32_t k[3];
};

static void
old_step(struct old_keys *z, uint8_t b)
{
	static uint32_t table[256];

	if (!table[1])
		for (uint32_t i = 0; i < 256; i++) {
			uint32_t c = i;

			for (int k = 0; k < 8; k++)
				c = c >> 1 ^ (c & 1 ? 0xedb88320 : 0);
			table[i] = c;
		}
	z->k[0] = z->k[0] >> 8 ^ table[(z->k[0] ^ b) & 255];
	z->k[1] = (z->k[1] + (z->k[0] & 255)) * 134775813 + 1;
	z->k[2] = z->k[2] >> 8 ^ table[(z->k[2] ^ z->k[1] >> 24) & 255];
}

static uint8_t
old_mask(const struct old_keys *z)
{
	uint32_t t = (z->k[2] | 2) & 0xffff;

	return (uint8_t)(t * (t ^ 1) >> 8);
}

void
old_start(uint32_t k[3], const char *word)
{
	struct old_keys z = { { 0x12345678, 0x23456789, 0x34567890 } };

	for (; *word; word++)
		old_step(&z, (uint8_t)*word);
	memcpy(k, z.k, sizeof(z.k));
}

void
old_seal(uint32_t k[3], uint8_t *p, size_t n)
{
	struct old_keys z;

	memcpy(z.k, k, sizeof(z.k));
	for (; n--; p++) {
		uint8_t plain = *p;

		*p = plain ^ old_mask(&z);
		old_step(&z, plain);
	}
	memcpy(k, z.k, sizeof(z.k));
}

struct sealed {
	struct old_keys old;
	struct aes aes;
	struct hmac hmac;
	uint8_t count[16], mask[16];
	int used;
	bool is_aes, ended;
	uint8_t buf[1 << 16];
};

/* WinZip counts from 1, and with the lowest byte first. */
void
aes_mask(const struct aes *a, uint8_t count[16], uint8_t mask[16], int *used,
    uint8_t *p, size_t n)
{
	for (; n--; p++) {
		if (*used == 16) {
			for (int i = 0; i < 16 && !++count[i]; i++)
				;
			aes_seal(a, count, 1, mask);
			*used = 0;
		}
		*p ^= mask[(*used)++];
	}
}

static bool
sealed_more(struct in *in)
{
	struct sealed *z = in->state;
	struct in *from = in->from;
	size_t n;

	if (!from->n && !in_next(from)) {
		in->error = from->error;
		return false;
	}
	n = from->n < sizeof(z->buf) ? from->n : sizeof(z->buf);
	memcpy(z->buf, from->p, n);
	in_pass(from, n);
	if (z->is_aes) {
		hmac_add(&z->hmac, z->buf, n);
		aes_mask(&z->aes, z->count, z->mask, &z->used, z->buf, n);
	} else
		for (size_t i = 0; i < n; i++) {
			z->buf[i] ^= old_mask(&z->old);
			old_step(&z->old, z->buf[i]);
		}
	in->p = z->buf;
	in->n = n;
	return true;
}

static const char *
password(const char *path)
{
	if (!set.password && set.ask)
		set.password = set.ask(path);
	return set.password;
}

static struct in *
old_open(struct reader *r, struct in *from, const struct member *m, const char *path)
{
	struct in *in = in_new(from, NULL, sealed_more, NULL, sizeof(struct sealed));
	struct sealed *z = in->state;
	const char *word = password(path);
	uint8_t head[12], want = (uint8_t)(m->flags & 8 ? m->time >> 8 : m->crc >> 24);

	if (!word)
		r->error = "it needs a password: --passphrase";
	else {
		old_start(z->old.k, word);
		if (in_read(in, head, 12) != 12)
			r->error = in->error ? in->error : "the end is missing";
		else if (head[11] != want)
			r->error = "the password is wrong";
	}
	return in;
}

static struct in *
aes_open_zip(struct reader *r, const struct member *m, uint64_t at, int strength,
    const char *path)
{
	static const int salts[4] = { 0, 8, 12, 16 };
	struct zip *zip = r->state;
	const char *word = password(path);
	uint8_t salt[18], key[66], sum[20], want[10];
	size_t size = (size_t)(8 + strength * 8), salt_n = (size_t)salts[strength];
	struct sealed *z;
	struct in *in, *from;

	if (!word) {
		r->error = "it needs a password: --passphrase";
		return NULL;
	}
	if (m->packed < salt_n + 12 || !in_seek(r->in, at) ||
	    in_read(r->in, salt, salt_n + 2) != salt_n + 2) {
		r->error = "the end is missing";
		return NULL;
	}
	key_from_text(SHA1, word, strlen(word), salt, salt_n, 1000, key, size * 2 + 2);
	if (memcmp(key + size * 2, salt + salt_n, 2)) {
		r->error = "the password is wrong";
		return NULL;
	}
	/* First see that nobody has changed anything. */
	from = in_part(r->in, at + salt_n + 2, m->packed - salt_n - 12);
	in = in_new(from, NULL, sealed_more, NULL, sizeof(struct sealed));
	z = in->state;
	z->is_aes = true;
	z->used = 16;
	hmac_start(&z->hmac, SHA1, key + size, size);
	while (in_next(from) || from->n) {
		hmac_add(&z->hmac, from->p, from->n);
		in_pass(from, from->n);
	}
	hmac_end(&z->hmac, sum);
	if (!in_seek(r->in, at + m->packed - 10) || in_read(r->in, want, 10) != 10 ||
	    memcmp(sum, want, 10)) {
		r->error = "the password is wrong, or it's damaged";
		in_close(in);
		return NULL;
	}
	in_close(from);
	in->from = in_part(r->in, at + salt_n + 2, m->packed - salt_n - 12);
	hmac_start(&z->hmac, SHA1, key + size, size);
	aes_start(&z->aes, key, size);
	zip->no_crc = true;
	return in;
}

/* ---- The list ---- */

static bool
list_read(struct reader *r)
{
	struct zip *z = r->state;
	struct in *in = r->in;
	struct stat st;
	uint64_t size, end, list_size, list_at, count, tail;
	uint8_t *buf, *p = NULL;

	if (fstat(in->fd, &st))
		return false;
	size = (uint64_t)st.st_size;
	tail = size < 65557 ? size : 65557;
	buf = get(tail + 1);
	if (!in_seek(in, size - tail) || in_read(in, buf, tail) != tail) {
		free(buf);
		return false;
	}
	for (size_t i = tail < 22 ? 0 : tail - 22 + 1; i-- > 0;)
		if (!memcmp(buf + i, "PK\5\6", 4) && i + 22 + le16(buf + i + 20) <=
		    tail) {
			p = buf + i;
			break;
		}
	if (!p) {
		free(buf);
		r->error = "the end is missing";
		return false;
	}
	end = size - tail + (uint64_t)(p - buf);
	count = le16(p + 10);
	list_size = le32(p + 12);
	list_at = le32(p + 16);
	if (p - buf >= 20 && !memcmp(p - 20, "PK\6\7", 4)) {
		uint64_t at = le64(p - 20 + 8);
		uint8_t big[56];

		if (!in_seek(in, at) || in_read(in, big, 56) != 56 ||
		    memcmp(big, "PK\6\6", 4)) {
			/* There's something in front of it. */
			at = end - 20 - 56;
			if (!in_seek(in, at) || in_read(in, big, 56) != 56 ||
			    memcmp(big, "PK\6\6", 4)) {
				free(buf);
				r->error = "it's damaged";
				return false;
			}
		}
		count = le64(big + 32);
		list_size = le64(big + 40);
		list_at = le64(big + 48);
		end = at;
	}
	free(buf);
	if (list_size > end || list_at > end - list_size || list_size > 1 << 30 ||
	    count > list_size / 46) {
		r->error = "it's damaged";
		return false;
	}
	z->offset = end - list_size - list_at;
	z->list = get(list_size + 1);
	if (!in_seek(in, end - list_size) || in_read(in, z->list, list_size) !=
	    list_size) {
		r->error = "the end is missing";
		return false;
	}
	z->m = get((count + 1) * sizeof(*z->m));
	for (size_t i = 0; i < list_size && z->count < count;) {
		struct member *m = &z->m[z->count];

		p = z->list + i;
		if (list_size - i < 46 || memcmp(p, "PK\1\2", 4)) {
			r->error = "it's damaged";
			return false;
		}
		*m = (struct member){ .at = le32(p + 42), .packed = le32(p + 20),
		    .size = le32(p + 24), .crc = le32(p + 16),
		    .flags = (uint16_t)le16(p + 8), .method = (uint16_t)le16(p + 10),
		    .made = (uint16_t)le16(p + 4), .time = (uint16_t)le16(p + 12),
		    .date = (uint16_t)le16(p + 14), .how = le32(p + 38),
		    .name = i + 46, .name_size = le16(p + 28),
		    .extra_size = le16(p + 30), .comment_size = le16(p + 32) };
		i += 46 + m->name_size + m->extra_size + m->comment_size;
		if (i > list_size) {
			r->error = "it's damaged";
			return false;
		}
		z->count++;
	}
	return true;
}

/* What DOS, and so Windows, called 128 to 255 */
static const uint16_t dos_letters[128] = {
	0xc7, 0xfc, 0xe9, 0xe2, 0xe4, 0xe0, 0xe5, 0xe7, 0xea, 0xeb, 0xe8, 0xef, 0xee,
	0xec, 0xc4, 0xc5, 0xc9, 0xe6, 0xc6, 0xf4, 0xf6, 0xf2, 0xfb, 0xf9, 0xff, 0xd6,
	0xdc, 0xa2, 0xa3, 0xa5, 0x20a7, 0x192, 0xe1, 0xed, 0xf3, 0xfa, 0xf1, 0xd1,
	0xaa, 0xba, 0xbf, 0x2310, 0xac, 0xbd, 0xbc, 0xa1, 0xab, 0xbb, 0x2591, 0x2592,
	0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556, 0x2555, 0x2563, 0x2551,
	0x2557, 0x255d, 0x255c, 0x255b, 0x2510, 0x2514, 0x2534, 0x252c, 0x251c,
	0x2500, 0x253c, 0x255e, 0x255f, 0x255a, 0x2554, 0x2569, 0x2566, 0x2560,
	0x2550, 0x256c, 0x2567, 0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552,
	0x2553, 0x256b, 0x256a, 0x2518, 0x250c, 0x2588, 0x2584, 0x258c, 0x2590,
	0x2580, 0x3b1, 0xdf, 0x393, 0x3c0, 0x3a3, 0x3c3, 0xb5, 0x3c4, 0x3a6, 0x398,
	0x3a9, 0x3b4, 0x221e, 0x3c6, 0x3b5, 0x2229, 0x2261, 0xb1, 0x2265, 0x2264,
	0x2320, 0x2321, 0xf7, 0x2248, 0xb0, 0x2219, 0xb7, 0x221a, 0x207f, 0xb2,
	0x25a0, 0xa0
};

static bool
is_utf8(const uint8_t *p, size_t n)
{
	for (size_t i = 0; i < n;) {
		int c = p[i++], more = c < 0x80 ? 0 : c >= 0xc2 && c < 0xe0 ? 1 :
		    c >= 0xe0 && c < 0xf0 ? 2 : c >= 0xf0 && c < 0xf5 ? 3 : -1;

		if (more < 0 || (size_t)more > n - i)
			return false;
		while (more--)
			if ((p[i++] & 0xc0) != 0x80)
				return false;
	}
	return true;
}

static char *
name_open(const struct member *m, const uint8_t *p)
{
	char *s, *to;

	if (set.charset && !(m->flags & 0x800))
		return to_utf8((const char *)p, m->name_size, set.charset);
	if (m->flags & 0x800 || is_utf8(p, m->name_size))
		return copy_n((const char *)p, m->name_size);
	s = to = get(m->name_size * 3 + 1);
	for (size_t i = 0; i < m->name_size; i++) {
		int c = p[i] < 128 ? p[i] : dos_letters[p[i] - 128];

		if (c < 0x80)
			*to++ = (char)c;
		else if (c < 0x800) {
			*to++ = (char)(0xc0 | c >> 6);
			*to++ = (char)(0x80 | (c & 63));
		} else {
			*to++ = (char)(0xe0 | c >> 12);
			*to++ = (char)(0x80 | (c >> 6 & 63));
			*to++ = (char)(0x80 | (c & 63));
		}
	}
	return s;
}

static int64_t
dos_time(const struct member *m)
{
	struct tm tm = { .tm_sec = (m->time & 31) * 2, .tm_min = m->time >> 5 & 63,
	    .tm_hour = m->time >> 11, .tm_mday = m->date & 31,
	    .tm_mon = (m->date >> 5 & 15) - 1, .tm_year = (m->date >> 9) + 80,
	    .tm_isdst = -1 };

	return (int64_t)mktime(&tm);
}

static uint64_t
number(const uint8_t *p, size_t n)
{
	uint64_t v = 0;

	for (size_t i = n < 8 ? n : 8; i-- > 0;)
		v = v << 8 | p[i];
	return v;
}

/* More about a file, in numbered pieces. Some are only in front of the file itself. */
static void
extras(struct member *m, struct entry *e, const uint8_t *p, size_t n, bool local,
    int *strength)
{
	while (n >= 4) {
		uint32_t kind = le16(p);
		size_t k = le16(p + 2);
		const uint8_t *q = p + 4;

		if (k > n - 4)
			break;
		n -= k + 4;
		p = q + k;
		switch (kind) {
		case 0x0001:			/* Numbers that are too big */
			if (local)
				break;
			if (m->size == 0xffffffff && k >= 8) {
				m->size = le64(q);
				q += 8;
				k -= 8;
			}
			if (m->packed == 0xffffffff && k >= 8) {
				m->packed = le64(q);
				q += 8;
				k -= 8;
			}
			if (m->at == 0xffffffff && k >= 8)
				m->at = le64(q);
			break;
		case 0x5455: {			/* Times */
			struct stamp *t[3] = { &e->mtime, &e->atime, &e->btime };
			int has = k ? *q : 0;

			q++;
			k -= k > 0;
			for (int i = 0; i < 3; i++)
				if (has >> i & 1 && k >= 4) {
					*t[i] = (struct stamp){ (int32_t)le32(q), 0,
					    true };
					q += 4;
					k -= 4;
				}
			break;
		}
		case 0x000a:			/* Times of Windows, in 100 ns */
			if (k >= 32 && le16(q + 4) == 1 && !e->atime.set) {
				struct stamp *t[3] = { &e->mtime, &e->atime,
				    &e->btime };

				for (int i = 0; i < 3; i++) {
					uint64_t v = le64(q + 8 + i * 8);

					*t[i] = (struct stamp){ (int64_t)(v /
					    10000000) - INT64_C(11644473600),
					    (int32_t)(v % 10000000) * 100, true };
				}
			}
			break;
		case 0x5855:
			if (k >= 8 && !e->mtime.set) {
				e->atime = (struct stamp){ le32(q), 0, true };
				e->mtime = (struct stamp){ le32(q + 4), 0, true };
			}
			if (k >= 12 && e->uid < 0) {
				e->uid = le16(q + 8);
				e->gid = le16(q + 10);
			}
			break;
		case 0x7855:
			if (k >= 4) {
				e->uid = le16(q);
				e->gid = le16(q + 2);
			}
			break;
		case 0x7875:			/* Owners */
			if (k >= 3 && q[0] == 1 && (size_t)q[1] + 3 <= k &&
			    (size_t)q[1] + 3 + q[2 + q[1]] <= k) {
				e->uid = (int64_t)number(q + 2, q[1]);
				e->gid = (int64_t)number(q + 3 + q[1], q[2 + q[1]]);
			}
			break;
		case 0x7075:			/* The name in UTF-8 */
			if (k > 5 && !local && q[0] == 1) {
				free(e->path);
				e->path = copy_n((const char *)q + 5, k - 5);
			}
			break;
		case 0x9901:			/* WinZip's encryption */
			if (k >= 7 && q[4] >= 1 && q[4] <= 3) {
				*strength = q[4];
				m->method = (uint16_t)le16(q + 5);
			}
			break;
		}
	}
}

static int
zip_next(struct reader *r, struct entry *e)
{
	static const struct { int number; const char *name; } methods[] = {
		{ STORE, "Stored" }, { DEFLATE, "Defl:N" }, { DEFLATE64, "Def64#" },
		{ BZIP, "BZip2" }, { LZMA, "LZMA" }, { ZSTD, "Zstd" }, { XZ, "XZ" }
	};
	struct zip *z = r->state;
	struct member *m;
	const uint8_t *name;
	uint8_t head[30], *more = NULL;
	int strength = 0;
	size_t n;
	uint64_t at;

	if (z->data)
		in_close(z->data);
	z->data = NULL;
	if (z->next == z->count)
		return 0;
	m = z->now = &z->m[z->next++];
	name = z->list + m->name;
	e->uid = e->gid = -1;
	e->path = name_open(m, name);
	extras(m, e, name + m->name_size, m->extra_size, false, &strength);
	n = strlen(e->path);
	e->has_size = true;
	if (m->made >> 8 == 3 || m->made >> 8 == 19)
		e->mode = (mode_t)(m->how >> 16);
	else if (!memchr(e->path, '/', n))
		for (size_t i = 0; i < n; i++)	/* The Windows way, by mistake */
			if (e->path[i] == '\\')
				e->path[i] = '/';
	if (!(e->mode & S_IFMT)) {
		bool folder = (n && e->path[n - 1] == '/') || m->how & 16;

		e->mode = (folder ? S_IFDIR : S_IFREG) | (e->mode ? e->mode :
		    (folder ? 0775 : 0664) & (m->how & 1 ? 0555u : 0777u));
	}

	at = m->at + z->offset;
	if (!in_seek(r->in, at) || in_read(r->in, head, 30) != 30 ||
	    memcmp(head, "PK\3\4", 4)) {
		r->error = r->in->error ? r->in->error : "it's damaged";
		return -1;
	}
	n = le16(head + 28);
	more = get(n + 1);
	(void)in_skip(r->in, le16(head + 26));
	if (in_read(r->in, more, n) == n)
		extras(m, e, more, n, true, &strength);
	free(more);
	at += 30 + le16(head + 26) + n;
	if (!e->mtime.set)
		e->mtime = (struct stamp){ dos_time(m), 0, true };
	e->size = m->size;
	e->packed = m->packed;
	e->crc = m->crc;
	e->method = "Unk:###";
	for (size_t i = 0; i < KNOWN(methods); i++)
		if (methods[i].number == m->method)
			e->method = methods[i].name;
	e->secret = m->flags & 1;
	z->crc = 0;
	z->done = 0;
	z->no_crc = z->checked = false;

	/* A folder has no data, and the data of a link is where it leads. */
	m->at = at;
	if (strength)
		m->flags |= (uint16_t)(strength << 14);
	if (S_ISLNK(e->mode)) {
		const uint8_t *p;
		ssize_t k;
		uint64_t where;
		size_t have = 0;

		e->link = get(1);
		while ((k = r->data(r, &p, &where)) > 0 && have + (size_t)k < 1 << 20) {
			e->link = get_more(e->link, have + (size_t)k + 1);
			memcpy(e->link + have, p, (size_t)k);
			e->link[have += (size_t)k] = '\0';
		}
		e->size = 0;
		if (k < 0)
			return -1;
		z->checked = true;
	} else if (!S_ISREG(e->mode))
		e->size = 0;
	return 1;
}

static struct in *
unpack(struct reader *r, const struct member *m, struct in *from)
{
	uint8_t head[9];
	lzma_options_lzma lzma = { 0 };
	lzma_filter filters[2] = { { LZMA_FILTER_LZMA1EXT, &lzma },
	    { LZMA_VLI_UNKNOWN, NULL } };
	struct in *in;

	switch (m->method) {
	case STORE: return from;
	case DEFLATE: return in_inflate(from, false);
	case DEFLATE64: return in_inflate(from, true);
	case BZIP: return in_bzip2(from);
	case XZ: return in_lzma_any(from, "xz");
	case ZSTD: case ZSTD_OLD: return in_zstd(from);
	case LZMA:
		if (in_read(from, head, 9) != 9 || le16(head + 2) != 5 ||
		    head[4] >= 225) {
			r->error = "it's damaged";
			return from;
		}
		lzma.lc = head[4] % 9;
		lzma.lp = head[4] / 9 % 5;
		lzma.pb = head[4] / 45;
		lzma.dict_size = le32(head + 5);
		lzma.ext_flags = LZMA_LZMA1EXT_ALLOW_EOPM;
		lzma_set_ext_size(lzma, m->size);
		in = in_lzma_raw(from, filters, m->size);
		return in;
	default:
		r->error = m->method == 98 ? "it's packed with PPMd, which isn't "
		    "known here: install 7-zip" :
		    "it's packed in a way that isn't known here: install 7-zip";
		return from;
	}
}

static ssize_t
zip_data(struct reader *r, const uint8_t **p, uint64_t *at)
{
	struct zip *z = r->state;
	struct member *m = z->now;
	struct entry e = { 0 };
	size_t n;

	if (z->checked)
		return 0;
	if (!z->data) {
		int strength = m->flags >> 14;
		struct in *in;

		e.path = name_open(m, z->list + m->name);
		if (m->flags & 1 && strength)
			in = aes_open_zip(r, m, m->at, strength, e.path);
		else {
			in = in_part(r->in, m->at, m->packed);
			if (m->flags & 1)
				in = old_open(r, in, m, e.path);
		}
		free(e.path);
		if (!r->error && in)
			in = unpack(r, m, in);
		if (r->error) {
			if (in)
				in_close(in);
			z->checked = true;
			return -1;
		}
		z->data = in;
	}
	if (!z->data->n && !in_next(z->data)) {
		z->checked = true;
		if (z->data->error)
			r->error = z->data->error;
		else if (z->done != m->size || (z->crc != m->crc && !(z->no_crc &&
		    !m->crc)))
			r->error = "it's damaged: the checksum doesn't fit";
		return r->error ? -1 : 0;
	}
	n = z->data->n;
	*p = z->data->p;
	*at = z->done;
	in_pass(z->data, n);
	z->crc = crc32_add(z->crc, *p, n);
	z->done += n;
	if (z->done > m->size) {
		r->error = "it's damaged: there's more than it says";
		z->checked = true;
		return -1;
	}
	return (ssize_t)n;
}

static void
zip_close(struct reader *r)
{
	struct zip *z = r->state;

	if (z->data)
		in_close(z->data);
	free(z->list);
	free(z->m);
	free(z);
}

bool
zip_open(struct reader *r)
{
	struct in *in = r->in;
	bool program = in->n > 64 && (!memcmp(in->p, "MZ", 2) ||
	    !memcmp(in->p, "\x7f" "ELF", 4) || !memcmp(in->p, "#!", 2));

	if (in->n < 4 || (memcmp(in->p, "PK\3\4", 4) && memcmp(in->p, "PK\5\6", 4) &&
	    memcmp(in->p, "PK00PK", 6) && !(program && in->can_seek)))
		return false;
	r->in = in = in_seekable(in);
	r->state = get(sizeof(struct zip));
	if (!list_read(r)) {
		if (program) {		/* One that isn't an archive, too */
			zip_close(r);
			r->state = NULL;
			r->error = NULL;
			(void)in_seek(in, 0);
			(void)in_look(in, 512);
			return false;
		}
		if (!r->error)
			r->error = "it's damaged";
	}
	r->format = "ZIP 2.0";
	r->next = zip_next;
	r->data = zip_data;
	r->close = zip_close;
	return true;
}
