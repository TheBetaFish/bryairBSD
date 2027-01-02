/* SPDX-License-Identifier: 0BSD */
/* Writing tar archives. What doesn't fit into the old head goes into one of pax, or for
 * GNU's format into entries with long names. */
#include <stdio.h>
#include <stdlib.h>

#include "archive.h"

enum { BLOCK = 512 };

struct tar {
	uint64_t pad;
	struct bytes pax;
};

static bool
octal(uint8_t *p, int digits, uint64_t v)
{
	bool fits = !(v >> (3 * digits));

	for (int i = digits; i-- > 0; v >>= 3)
		p[i] = (uint8_t)('0' + (fits ? v & 7 : 7));
	return fits;
}

/* GNU's way for what has too many digits */
static void
octal_or_more(uint8_t *p, int size, int64_t v)
{
	if (v >= 0 && octal(p, size - 1, (uint64_t)v))
		return;
	for (int i = size; i-- > 1; v >>= 8)
		p[i] = (uint8_t)v;
	p[0] = v < 0 ? 0xff : 0x80;
}

static void
words(struct bytes *b, const char *key, const void *value, size_t n)
{
	size_t size = strlen(key) + n + 3, digits = 1, all;
	char head[24];

	/* The length counts itself. */
	for (all = size + digits; (size_t)snprintf(head, sizeof(head), "%zu", all) !=
	    digits; all = size + digits)
		digits = strlen(head);
	bytes_add(b, head, digits);
	bytes_add(b, " ", 1);
	bytes_add(b, key, strlen(key));
	bytes_add(b, "=", 1);
	bytes_add(b, value, n);
	bytes_add(b, "\n", 1);
}

static void
word(struct bytes *b, const char *key, const char *value)
{
	words(b, key, value, strlen(value));
}

static void
word_number(struct bytes *b, const char *key, int64_t v)
{
	char s[24];

	(void)snprintf(s, sizeof(s), "%jd", (intmax_t)v);
	word(b, key, s);
}

static void
word_time(struct bytes *b, const char *key, const struct stamp *t)
{
	char s[40];
	int n;
	int64_t v = t->s;
	int32_t ns = t->ns;

	if (!t->set)
		return;
	if (v < 0 && ns) {
		v++;
		ns = 1000000000 - ns;
	}
	n = snprintf(s, sizeof(s), "%s%jd", t->s < 0 && !v ? "-" : "", (intmax_t)v);
	if (ns) {
		n += snprintf(s + n, sizeof(s) - (size_t)n, ".%09d", ns);
		while (s[n - 1] == '0')
			s[--n] = '\0';
	}
	word(b, key, s);
}

/* 7 bits are the same everywhere. */
static bool
is_plain(const char *s)
{
	while (*s)
		if (*s++ & 0x80)
			return false;
	return true;
}

/* Where to cut a name in two, so that it fits. Returns -1 if it can't be. */
static int
cut(const char *s, size_t n)
{
	if (n <= 100)
		return 0;
	for (size_t i = n - 101; i < n - 1 && i <= 155; i++)
		if (i && s[i] == '/')
			return (int)i;
	return -1;
}

/* dir/name -> dir/between/name, in at most 100 bytes */
static char *
name_between(const char *path, const char *between)
{
	size_t n = strlen(path), at, k = strlen(between);
	char *s;

	while (n && path[n - 1] == '/')
		n--;
	for (at = n; at && path[at - 1] != '/'; at--)
		;
	if (at + k + 2 > 99)
		at = 0;
	if (at + k + 1 + n - at > 99)
		n = 99 - k - 1;
	s = text("%.*s%s/%.*s", (int)at, path, between, (int)(n - at), path + at);
	return s;
}

static void
head_put(struct out *out, uint8_t *h)
{
	unsigned sum = 0;

	memset(h + 148, ' ', 8);
	for (int i = 0; i < BLOCK; i++)
		sum += h[i];
	(void)octal(h + 148, 6, sum);
	h[154] = '\0';
	out_write(out, h, BLOCK);
}

static void
pad_put(struct out *out, uint64_t n)
{
	out_zeros(out, -n % BLOCK);
}

static void
long_name(struct out *out, const char *s, char kind)
{
	uint8_t h[BLOCK] = "././@LongLink";

	(void)octal(h + 100, 7, 0644);
	(void)octal(h + 108, 7, 0);
	(void)octal(h + 116, 7, 0);
	(void)octal(h + 124, 11, strlen(s) + 1);
	(void)octal(h + 136, 11, 0);
	h[156] = (uint8_t)kind;
	memcpy(h + 257, "ustar  ", 8);
	head_put(out, h);
	out_write(out, s, strlen(s) + 1);
	pad_put(out, strlen(s) + 1);
}

static void
notes(struct bytes *b, const struct entry *e)
{
	static const char base64[] =
	    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

	for (const struct note *n = e->notes; n; n = n->next) {
		char *key = text("SCHILY.xattr.%s", n->name);

		if (strchr(n->name, '=')) {
			/* That would look like its end: libarchive's way, then */
			struct bytes name = { 0 }, value = { 0 };

			bytes_add(&name, "LIBARCHIVE.xattr.", 17);
			for (const char *p = n->name; *p; p++) {
				char hex[4];

				(void)snprintf(hex, sizeof(hex), *p == '=' ||
				    *p == '%' ? "%%%02X" : "%c", *p);
				bytes_add(&name, hex, strlen(hex));
			}
			bytes_add(&name, "", 1);
			for (size_t i = 0; i < n->n; i += 3) {
				uint32_t v = 0;
				size_t k = n->n - i < 3 ? n->n - i : 3;

				for (size_t j = 0; j < 3; j++)
					v = v << 8 | (j < k ? n->p[i + j] : 0);
				for (size_t j = 0; j <= k; j++)
					bytes_add(&value, &base64[v >> (18 - 6 * j) &
					    63], 1);
			}
			words(b, (const char *)name.p, value.n ? (char *)value.p : "",
			    value.n);
			free(name.p);
			free(value.p);
		} else
			words(b, key, n->p, n->n);
		free(key);
	}
}

static bool
tar_entry(struct writer *w, struct entry *e)
{
	struct tar *t = w->state;
	struct bytes *b = &t->pax;
	uint8_t h[BLOCK] = { 0 };
	bool v7 = !strcmp(w->kind, "v7"), gnu = !strcmp(w->kind, "gnu");
	bool pax = !strcmp(w->kind, "pax"), can = pax || !strcmp(w->kind, "paxr");
	uint64_t size = has_data(e) ? e->size : 0, map_size = 0;
	struct bytes map = { 0 };
	size_t n;
	int at;
	const char *path, *why = NULL;
	char *slash = NULL, *other = NULL, kind;

	b->n = 0;
	path = e->path;
	n = strlen(path);
	if (S_ISDIR(e->mode) && (!n || path[n - 1] != '/')) {
		path = slash = text("%s/", path);
		n++;
	}
	if (e->hard)
		kind = '1';
	else switch (e->mode & S_IFMT) {
	case S_IFLNK: kind = '2'; break;
	case S_IFCHR: kind = '3'; break;
	case S_IFBLK: kind = '4'; break;
	case S_IFDIR: kind = '5'; break;
	case S_IFIFO: kind = '6'; break;
	case S_IFREG: kind = '0'; break;
	default:
		complain("%s: tar archives can't have sockets", e->path);
		free(slash);
		return false;
	}
	if (v7 && strchr("346", kind))
		why = "this old format has no devices and pipes";

	at = cut(path, n);
	if (v7 && at)
		at = -1;
	if (gnu) {
		if (e->link && strlen(e->link) > 100)
			long_name(w->out, e->link, 'K');
		if (n > 100)
			long_name(w->out, path, 'L');
		at = 0;
	} else if (can) {
		if (at < 0 || !is_plain(path))
			word(b, "path", path);
		if (e->link && (strlen(e->link) > 100 || !is_plain(e->link)))
			word(b, "linkpath", e->link);
		if (at < 0)
			at = 0;
	} else if (at < 0 || (e->link && strlen(e->link) > 100))
		why = "the name is too long for this format";

	(void)octal(h + 100, 6, e->mode & ALLPERMS);
	h[106] = ' ';
	if (gnu) {
		octal_or_more(h + 108, 8, e->uid);
		octal_or_more(h + 116, 8, e->gid);
		octal_or_more(h + 136, 12, e->mtime.s);
	} else {
		int64_t sign = e->mtime.s < 0 ? 0 : e->mtime.s;
		bool fits = octal(h + 108, 6, (uint64_t)e->uid);

		h[114] = ' ';
		if (!fits && can)
			word_number(b, "uid", e->uid);
		else if (!fits)
			why = "the number of its owner is too big for this format";
		fits = octal(h + 116, 6, (uint64_t)e->gid);
		h[122] = ' ';
		if (!fits && can)
			word_number(b, "gid", e->gid);
		else if (!fits)
			why = "the number of its group is too big for this format";
		fits = octal(h + 136, 11, (uint64_t)sign) && e->mtime.s >= 0;
		h[147] = ' ';
		if (!fits && can && !pax)
			word_time(b, "mtime", &e->mtime);
	}
	h[156] = (uint8_t)kind;
	if (v7) {
		if (kind == '0' || kind == '5')
			h[156] = '\0';
	} else {
		memcpy(h + 257, gnu ? "ustar  " : "ustar\0" "00", 8);
		if (e->uname) {
			memcpy(h + 265, e->uname, strnlen(e->uname, 31));
			if (can && (strlen(e->uname) > 31 || !is_plain(e->uname)))
				word(b, "uname", e->uname);
		}
		if (e->gname) {
			memcpy(h + 297, e->gname, strnlen(e->gname, 31));
			if (can && (strlen(e->gname) > 31 || !is_plain(e->gname)))
				word(b, "gname", e->gname);
		}
		if (kind == '3' || kind == '4' || !gnu) {
			bool dev = kind == '3' || kind == '4';

			if (!octal(h + 329, 6, dev ? e->major : 0) && can)
				word_number(b, "SCHILY.devmajor", e->major);
			if (!octal(h + 337, 6, dev ? e->minor : 0) && can)
				word_number(b, "SCHILY.devminor", e->minor);
			h[335] = h[343] = ' ';
		}
	}
	if (can) {
		static const char *const acl[ACL_KINDS] = { "SCHILY.acl.access",
		    "SCHILY.acl.default", "SCHILY.acl.ace" };

		for (int i = 0; i < ACL_KINDS; i++)
			if (e->acl[i])
				word(b, acl[i], e->acl[i]);
		if (e->fflags)
			word(b, "SCHILY.fflags", e->fflags);
		notes(b, e);
	}
	if (w->sparse && e->pieces && size) {
		char line[48];
		int k = snprintf(line, sizeof(line), "%zu\n", e->piece_count);

		bytes_add(&map, line, (size_t)k);
		size = 0;
		for (size_t i = 0; i < e->piece_count; i++) {
			k = snprintf(line, sizeof(line), "%ju\n%ju\n",
			    (uintmax_t)e->pieces[i].at, (uintmax_t)e->pieces[i].n);
			bytes_add(&map, line, (size_t)k);
			size += e->pieces[i].n;
		}
		map_size = (map.n + BLOCK - 1) / BLOCK * BLOCK;
		word(b, "GNU.sparse.major", "1");
		word(b, "GNU.sparse.minor", "0");
		word(b, "GNU.sparse.name", path);
		word_number(b, "GNU.sparse.realsize", (int64_t)e->size);
		path = other = name_between(path, "GNUSparseFile.0");
		at = 0;
	}
	size += map_size;
	if (gnu)
		octal_or_more(h + 124, 12, (int64_t)size);
	else {
		bool fits = octal(h + 124, 11, size);

		h[135] = ' ';
		if (!fits && can)
			word_number(b, "size", (int64_t)size);
		else if (!fits)
			why = "it's too big for this format";
	}
	if (why) {
		complain("%s: %s", e->path, why);
		free(slash);
		free(map.p);
		return false;
	}
	/* If there is more to say anyway, the fractions of a second can be said, too. */
	if (pax || (b->n && e->mtime.ns))
		word_time(b, "mtime", &e->mtime);
	if (pax) {
		word_time(b, "atime", &e->atime);
		word_time(b, "ctime", &e->ctime);
		word_time(b, "LIBARCHIVE.creationtime", &e->btime);
	}

	n = strlen(path);
	if (at > 0) {
		memcpy(h + 345, path, (size_t)at);
		memcpy(h, path + at + 1, n - (size_t)at - 1);
	} else
		memcpy(h, path, n < 100 ? n : 100);
	if (e->link)
		memcpy(h + 157, e->link, strnlen(e->link, 100));
	if (b->n) {
		uint8_t x[BLOCK];
		char *name = name_between(path, "PaxHeader");

		memcpy(x, h, BLOCK);
		memset(x, 0, 100);
		memset(x + 157, 0, 100);
		memset(x + 345, 0, 155);
		memcpy(x, name, strlen(name));
		free(name);
		(void)octal(x + 100, 6, 0644);
		(void)octal(x + 124, 11, b->n);
		x[156] = 'x';
		head_put(w->out, x);
		out_write(w->out, b->p, b->n);
		pad_put(w->out, b->n);
	}
	head_put(w->out, h);
	if (map.n) {
		out_write(w->out, map.p, map.n);
		pad_put(w->out, map.n);
	}
	t->pad = -size % BLOCK;
	free(map.p);
	free(slash);
	free(other);
	return true;
}

static void
tar_data(struct writer *w, const uint8_t *p, size_t n)
{
	out_write(w->out, p, n);
}

static void
tar_end(struct writer *w)
{
	struct tar *t = w->state;

	out_zeros(w->out, t->pad);
	t->pad = 0;
}

static void
tar_close(struct writer *w)
{
	out_zeros(w->out, 2 * BLOCK);
	free(((struct tar *)w->state)->pax.p);
}

void
tar_make(struct writer *w)
{
	w->state = get(sizeof(struct tar));
	w->entry = tar_entry;
	w->data = tar_data;
	w->end = tar_end;
	w->close = tar_close;
	w->links = true;
	w->sparse = !strncmp(w->kind, "pax", 3);
}
