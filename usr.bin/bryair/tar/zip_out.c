/* SPDX-License-Identifier: 0BSD */
/* Writing zip files. The size of what's packed stands before it, but is only known after
 * it: small files are kept until then, and others have it behind them as well. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "archive.h"
#include "../net/crypto.h"

enum { KEEP = 1 << 22, BIG = 0xfff00000 };

struct zip {
	struct bytes list;		/* What comes at the end */
	uint64_t count;

	/* The file now */
	uint64_t start, packed;
	uint32_t crc;
	bool folder, big, sent;
	uint8_t head[30], more[64];
	size_t more_size;
	char *name;
	uint32_t how;
	uint16_t version;
	struct bytes kept;
	struct out *pack;

	bool old, sealed;		/* Kinds of encryption */
	uint32_t keys[3];
	struct aes aes;
	struct hmac hmac;
	uint8_t count_now[16], mask[16];
	int used;
};

static void
send(struct writer *w)
{
	struct zip *z = w->state;

	if (!z->sent) {
		out_write(w->out, z->head, 30);
		out_write(w->out, z->name, strlen(z->name));
		out_write(w->out, z->more, z->more_size);
		z->sent = true;
	}
	out_write(w->out, z->kept.p, z->kept.n);
	z->kept.n = 0;
}

static void
packed_write(struct out *out, const uint8_t *p, size_t n)
{
	struct writer *w = *(struct writer **)out->state;
	struct zip *z = w->state;

	z->packed += n;
	bytes_add(&z->kept, p, n);
	if (z->old)
		old_seal(z->keys, z->kept.p + z->kept.n - n, n);
	if (z->sealed) {
		aes_mask(&z->aes, z->count_now, z->mask, &z->used,
		    z->kept.p + z->kept.n - n, n);
		hmac_add(&z->hmac, z->kept.p + z->kept.n - n, n);
	}
	if (z->kept.n > KEEP)
		send(w);
}

static void
seal_start(struct zip *z, uint32_t when)
{
	const char *word = set.password ? set.password : set.ask ? set.ask(NULL) : NULL;

	if (!word)
		die("it needs a password: --passphrase");
	set.password = word;
	if (z->old) {
		uint8_t start[12];

		random_bytes(start, sizeof(start));
		start[11] = (uint8_t)(when >> 8);
		old_start(z->keys, word);
		old_seal(z->keys, start, sizeof(start));
		bytes_add(&z->kept, start, sizeof(start));
		z->packed = 12;
	} else {
		size_t size = !strcmp(set.seal, "aes128") ? 16 : 32;
		uint8_t salt[16], key[66];

		random_bytes(salt, sizeof(salt));
		key_from_text(SHA1, word, strlen(word), salt, size / 2, 1000, key,
		    size * 2 + 2);
		aes_start(&z->aes, key, size);
		hmac_start(&z->hmac, SHA1, key + size, size);
		bytes_add(&z->kept, salt, size / 2);
		bytes_add(&z->kept, key + size * 2, 2);
		memset(z->count_now, 0, 16);
		z->used = 16;
		z->packed = size / 2 + 2;
	}
}

static bool
zip_entry(struct writer *w, struct entry *e)
{
	struct zip *z = w->state;
	size_t n = strlen(e->path);
	time_t t = (time_t)e->mtime.s;
	struct tm tm;
	uint32_t when, day;
	uint16_t flags = 0, method;
	uint8_t *p;
	uint64_t size = S_ISLNK(e->mode) ? strlen(e->link) : has_data(e) ? e->size : 0;
	bool pack = size && !set.store;

	if (!S_ISREG(e->mode) && !S_ISDIR(e->mode) && !S_ISLNK(e->mode)) {
		complain("%s: zip files can't have devices, pipes, and sockets",
		    e->path);
		return false;
	}
	z->folder = S_ISDIR(e->mode);
	z->name = z->folder && n && e->path[n - 1] != '/' ? text("%s/", e->path) :
	    copy(e->path);
	if (strlen(z->name) > 65535) {
		complain("%s: the name is too long for this format", e->path);
		free(z->name);
		return false;
	}
	for (const char *s = z->name; *s; s++)
		if (*s & 0x80)
			flags |= 0x800;
	(void)localtime_r(&t, &tm);
	if (tm.tm_year < 80)
		tm = (struct tm){ .tm_year = 80, .tm_mday = 1 };
	when = (uint32_t)(tm.tm_hour << 11 | tm.tm_min << 5 | tm.tm_sec / 2);
	day = (uint32_t)((tm.tm_year - 80) << 9 | (tm.tm_mon + 1) << 5 | tm.tm_mday);

	z->start = w->out->n;
	z->packed = 0;
	z->crc = 0;
	z->kept.n = 0;
	z->sent = false;
	z->big = size >= BIG;
	z->how = (uint32_t)e->mode << 16 | (z->folder ? 16 : 0);
	method = pack ? 8 : 0;
	z->version = z->big ? 45 : pack || z->folder ? 20 : 10;
	z->old = z->sealed = false;
	if (set.seal && size) {
		flags |= 1;
		if (!strcmp(set.seal, "zipcrypt")) {
			z->old = true;
			flags |= 8;
		} else {
			z->sealed = true;
			z->version = 51;
		}
		seal_start(z, when);
	}

	/* Times, owners, and if needed the sizes and the way it's sealed */
	p = z->more;
	if (z->big) {
		to_le(p, 1, 2);
		to_le(p + 2, 16, 2);
		memset(p + 4, 0, 16);
		p += 20;
	}
	to_le(p, 0x5455, 2);
	to_le(p + 2, e->atime.set ? 9 : 5, 2);
	p[4] = e->atime.set ? 3 : 1;
	to_le(p + 5, (uint64_t)e->mtime.s, 4);
	p += 9;
	if (e->atime.set) {
		to_le(p, (uint64_t)e->atime.s, 4);
		p += 4;
	}
	if (e->uid >= 0) {
		to_le(p, 0x7875, 2);
		to_le(p + 2, 11, 2);
		p[4] = 1;
		p[5] = p[10] = 4;
		to_le(p + 6, (uint64_t)e->uid, 4);
		to_le(p + 11, (uint64_t)e->gid, 4);
		p += 15;
	}
	if (z->sealed) {
		to_le(p, 0x9901, 2);
		to_le(p + 2, 7, 2);
		memcpy(p + 4, "\2\0AE", 4);
		p[8] = !strcmp(set.seal, "aes128") ? 1 : 3;
		to_le(p + 9, method, 2);
		p += 11;
		method = 99;
	}
	z->more_size = (size_t)(p - z->more);

	p = z->head;
	memcpy(p, "PK\3\4", 4);
	to_le(p + 4, z->version, 2);
	to_le(p + 6, flags, 2);
	to_le(p + 8, method, 2);
	to_le(p + 10, when, 2);
	to_le(p + 12, day, 2);
	to_le(p + 14, 0, 4);
	to_le(p + 18, z->big ? UINT32_MAX : 0, 4);
	to_le(p + 22, size >= BIG ? UINT32_MAX : size, 4);
	to_le(p + 26, strlen(z->name), 2);
	to_le(p + 28, z->more_size, 2);
	if (size > KEEP / 2)		/* It can be too much to keep: it's told after it, then. */
		p[6] |= 8;

	z->pack = out_new(NULL, packed_write, NULL, sizeof(w));
	*(struct writer **)z->pack->state = w;
	if (pack)
		z->pack = out_deflate(z->pack, set.level < 0 ? 6 : set.level);
	if (S_ISLNK(e->mode) && size) {
		z->crc = crc32_add(0, e->link, size);
		out_write(z->pack, e->link, size);
	}
	return true;
}

static void
zip_data(struct writer *w, const uint8_t *p, size_t n)
{
	struct zip *z = w->state;

	z->crc = crc32_add(z->crc, p, n);
	out_write(z->pack, p, n);
}

static void
zip_end(struct writer *w)
{
	struct zip *z = w->state;
	struct out *first = z->pack;
	uint64_t size = first->n;
	uint8_t c[46], end[24], big[28];
	size_t big_size = 0, more = 0;

	out_finish(first);
	if (z->sealed) {
		uint8_t sum[20];

		hmac_end(&z->hmac, sum);
		bytes_add(&z->kept, sum, 10);
		z->packed += 10;
		z->crc = 0;
	}
	if (!z->sent) {
		to_le(z->head + 14, z->crc, 4);
		if (!z->big)
			to_le(z->head + 18, z->packed, 4);
		if (!z->old)
			z->head[6] &= (uint8_t)~8;
	} else if (!z->big && z->packed > UINT32_MAX)
		die("%s: it grew too much", z->name);
	if (z->big) {
		to_le(z->more + 4, size, 8);
		to_le(z->more + 12, z->packed, 8);
	}
	send(w);
	if (z->head[6] & 8) {
		memcpy(end, "PK\7\10", 4);
		to_le(end + 4, z->crc, 4);
		to_le(end + 8, z->packed, z->big ? 8 : 4);
		to_le(end + (z->big ? 16 : 12), size, z->big ? 8 : 4);
		out_write(w->out, end, z->big ? 24 : 16);
	}

	/* And once more for the list */
	if (z->big || z->start >= UINT32_MAX) {
		to_le(big, 1, 2);
		more = z->big ? 20 : 0;
		big_size = 4;
		if (z->big) {
			to_le(big + 4, size, 8);
			to_le(big + 12, z->packed, 8);
			big_size = 20;
		}
		if (z->start >= UINT32_MAX) {
			to_le(big + big_size, z->start, 8);
			big_size += 8;
		}
		to_le(big + 2, big_size - 4, 2);
	}
	memset(c, 0, sizeof(c));
	memcpy(c, "PK\1\2", 4);
	to_le(c + 4, 3 << 8 | (z->version > 20 ? z->version : 20), 2);
	memcpy(c + 6, z->head + 4, 10);
	to_le(c + 16, z->crc, 4);
	to_le(c + 20, z->big ? UINT32_MAX : z->packed, 4);
	to_le(c + 24, z->big ? UINT32_MAX : size, 4);
	to_le(c + 28, strlen(z->name), 2);
	to_le(c + 30, big_size + z->more_size - more, 2);
	to_le(c + 38, z->how, 4);
	to_le(c + 42, z->start >= UINT32_MAX ? UINT32_MAX : z->start, 4);
	bytes_add(&z->list, c, 46);
	bytes_add(&z->list, z->name, strlen(z->name));
	bytes_add(&z->list, big, big_size);
	bytes_add(&z->list, z->more + more, z->more_size - more);
	free(z->name);
	z->count++;
}

static void
zip_close(struct writer *w)
{
	struct zip *z = w->state;
	uint64_t at = w->out->n;
	uint8_t e[22] = "PK\5\6", big[76] = "PK\6\6";

	out_write(w->out, z->list.p, z->list.n);
	if (z->count >= 65535 || at >= UINT32_MAX || z->list.n >= UINT32_MAX) {
		to_le(big + 4, 44, 8);
		to_le(big + 12, 3 << 8 | 45, 2);
		to_le(big + 14, 45, 2);
		to_le(big + 24, z->count, 8);
		to_le(big + 32, z->count, 8);
		to_le(big + 40, z->list.n, 8);
		to_le(big + 48, at, 8);
		memcpy(big + 56, "PK\6\7", 4);
		to_le(big + 64, at + z->list.n, 8);
		to_le(big + 72, 1, 4);
		out_write(w->out, big, 76);
	}
	to_le(e + 8, z->count >= 65535 ? 65535 : z->count, 2);
	to_le(e + 10, z->count >= 65535 ? 65535 : z->count, 2);
	to_le(e + 12, z->list.n >= UINT32_MAX ? UINT32_MAX : z->list.n, 4);
	to_le(e + 16, at >= UINT32_MAX ? UINT32_MAX : at, 4);
	out_write(w->out, e, 22);
	free(z->list.p);
	free(z->kept.p);
}

void
zip_make(struct writer *w)
{
	w->state = get(sizeof(struct zip));
	w->entry = zip_entry;
	w->data = zip_data;
	w->end = zip_end;
	w->close = zip_close;
}
