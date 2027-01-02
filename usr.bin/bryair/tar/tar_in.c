/* SPDX-License-Identifier: 0BSD */
/* Reading tar archives: POSIX's ustar and pax, GNU's, star's, and the old ones */
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>

#include "archive.h"

enum { BLOCK = 512, MOST_TEXT = 1 << 26 };

struct tar {
	uint64_t left, pad;		/* Of the data, as it's in the file */
	size_t piece;
	uint64_t at;			/* In that piece */
	struct entry *now;
	struct entry all;		/* What pax says for all files that follow */
	bool any;

	/* What GNU says about holes in the words of pax */
	int sparse_major;
	char *sparse_name;
	uint64_t real_size;
	bool has_real_size;
	uint64_t *numbers;
	size_t number_count;
};

static bool
checksum_fits(const uint8_t *h)
{
	long a = 0, b = 0, want = 0;
	int i = 148;

	/* Some old ones added up signed bytes. */
	for (int k = 0; k < BLOCK; k++) {
		int c = k >= 148 && k < 156 ? ' ' : h[k];

		a += c;
		b += (signed char)c;
	}
	while (i < 156 && (h[i] == ' ' || h[i] == 0))
		i++;
	if (i == 156)
		return false;
	for (; i < 156 && h[i] >= '0' && h[i] <= '7'; i++)
		want = want * 8 + h[i] - '0';
	return want == a || want == b;
}

static bool
is_zero(const uint8_t *p, size_t n)
{
	while (n--)
		if (*p++)
			return false;
	return true;
}

/* In octal digits, or in binary if the first bit is set */
static int64_t
number(const uint8_t *p, int n)
{
	int64_t v = 0;

	if (*p & 0x80) {
		v = *p & 0x40 ? -1 : 0;
		v = (int64_t)((uint64_t)v << 6 | (*p & 0x3f));
		for (int i = 1; i < n; i++) {
			if (v > INT64_MAX >> 8 || v < INT64_MIN >> 8)
				return INT64_MAX;
			v = (int64_t)((uint64_t)v << 8 | p[i]);
		}
		return v;
	}
	while (n && (*p == ' ' || *p == '\t')) {
		p++;
		n--;
	}
	for (; n && *p >= '0' && *p <= '7'; p++, n--) {
		if (v > INT64_MAX >> 3)
			return INT64_MAX;
		v = v << 3 | (*p - '0');
	}
	return v;
}

static char *
field(const uint8_t *p, size_t n)
{
	return copy_n((const char *)p, strnlen((const char *)p, n));
}

static void
add_piece(struct entry *e, uint64_t at, uint64_t n)
{
	if (e->piece_count % 64 == 0)
		e->pieces = get_more(e->pieces, (e->piece_count + 64) *
		    sizeof(*e->pieces));
	e->pieces[e->piece_count++] = (struct piece){ at, n };
}

/* ---- pax ---- */

static struct stamp
stamp_read(const char *s)
{
	struct stamp t = { 0, 0, true };
	bool minus = *s == '-';
	int digits = 0;

	errno = 0;
	t.s = strtoll(s, NULL, 10);
	s += strcspn(s, ".");
	if (*s == '.')
		for (s++; digits < 9; digits++)
			t.ns = t.ns * 10 + (isdigit((unsigned char)*s) ? *s++ - '0' : 0);
	if (minus && t.ns) {
		t.s--;
		t.ns = 1000000000 - t.ns;
	}
	return t;
}

/* %20 is a blank, and so on. */
static void
percent_open(char *s)
{
	char *to = s;

	for (; *s; s++)
		if (*s == '%' && isxdigit((unsigned char)s[1]) &&
		    isxdigit((unsigned char)s[2])) {
			char hex[3] = { s[1], s[2], 0 };

			*to++ = (char)strtol(hex, NULL, 16);
			s += 2;
		} else
			*to++ = *s;
	*to = '\0';
}

static size_t
base64_open(const char *s, size_t n, uint8_t *to)
{
	static const char digits[] =
	    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	uint32_t v = 0;
	size_t size = 0;
	int bits = 0;

	for (; n--; s++) {
		const char *at = *s ? strchr(digits, *s) : NULL;

		if (!at)
			continue;
		v = v << 6 | (uint32_t)(at - digits);
		if ((bits += 6) >= 8)
			to[size++] = (uint8_t)(v >> (bits -= 8));
	}
	return size;
}

static void
add_number(struct tar *t, const char *s)
{
	if (t->number_count % 64 == 0)
		t->numbers = get_more(t->numbers, (t->number_count + 64) *
		    sizeof(*t->numbers));
	t->numbers[t->number_count++] = strtoull(s, NULL, 10);
}

static void
pax_word(struct tar *t, struct entry *e, const char *key, const char *v, size_t n)
{
	static const struct { const char *key; size_t at; } texts[] = {
		{ "path", offsetof(struct entry, path) },
		{ "linkpath", offsetof(struct entry, link) },
		{ "uname", offsetof(struct entry, uname) },
		{ "gname", offsetof(struct entry, gname) },
		{ "SCHILY.fflags", offsetof(struct entry, fflags) },
		{ "SCHILY.acl.access", offsetof(struct entry, acl[ACL_ACCESS]) },
		{ "SCHILY.acl.default", offsetof(struct entry, acl[ACL_DEFAULT]) },
		{ "SCHILY.acl.ace", offsetof(struct entry, acl[ACL_NFS4]) },
	}, stamps[] = {
		{ "mtime", offsetof(struct entry, mtime) },
		{ "atime", offsetof(struct entry, atime) },
		{ "ctime", offsetof(struct entry, ctime) },
		{ "LIBARCHIVE.creationtime", offsetof(struct entry, btime) },
	};
	static const char plain[] = "SCHILY.xattr.", coded[] = "LIBARCHIVE.xattr.",
	    sparse[] = "GNU.sparse.";

	for (size_t i = 0; i < KNOWN(texts); i++)
		if (!strcmp(key, texts[i].key)) {
			set_text((char **)(void *)((char *)e + texts[i].at), *v ? v :
			    NULL);
			return;
		}
	for (size_t i = 0; i < KNOWN(stamps); i++)
		if (!strcmp(key, stamps[i].key)) {
			if (*v)
				*(struct stamp *)(void *)((char *)e + stamps[i].at) =
				    stamp_read(v);
			return;
		}
	if (!strcmp(key, "size")) {
		e->size = strtoull(v, NULL, 10);
		e->has_size = true;
	} else if (!strcmp(key, "uid"))
		e->uid = strtoll(v, NULL, 10);
	else if (!strcmp(key, "gid"))
		e->gid = strtoll(v, NULL, 10);
	else if (!strcmp(key, "SCHILY.devmajor"))
		e->major = (uint32_t)strtoul(v, NULL, 10);
	else if (!strcmp(key, "SCHILY.devminor"))
		e->minor = (uint32_t)strtoul(v, NULL, 10);
	else if (!strcmp(key, "SCHILY.realsize")) {
		t->real_size = strtoull(v, NULL, 10);
		t->has_real_size = true;
	} else if (!strncmp(key, plain, sizeof(plain) - 1))
		entry_note(e, key + sizeof(plain) - 1, v, n);
	else if (!strncmp(key, coded, sizeof(coded) - 1)) {
		char *name = copy(key + sizeof(coded) - 1);
		uint8_t *data = get(n + 1);

		percent_open(name);
		entry_note(e, name, data, base64_open(v, n, data));
		free(name);
		free(data);
	} else if (!strncmp(key, sparse, sizeof(sparse) - 1)) {
		key += sizeof(sparse) - 1;
		if (!strcmp(key, "major"))
			t->sparse_major = atoi(v);
		else if (!strcmp(key, "name"))
			set_text(&t->sparse_name, v);
		else if (!strcmp(key, "size") || !strcmp(key, "realsize")) {
			t->real_size = strtoull(v, NULL, 10);
			t->has_real_size = true;
		} else if (!strcmp(key, "offset") || !strcmp(key, "numbytes"))
			add_number(t, v);
		else if (!strcmp(key, "map"))
			while (*v) {
				add_number(t, v);
				v += strcspn(v, ",");
				v += *v == ',';
			}
	}
}

/* Each line has its own length at the start: "22 mtime=1698765432.5\n". */
static bool
pax_read(struct tar *t, struct entry *e, char *p, size_t n)
{
	while (n) {
		char *key, *value, *stop = p + n;
		size_t size = 0;

		if (!*p)		/* Only filled up */
			return true;
		for (key = p; key < stop && isdigit((unsigned char)*key); key++)
			if ((size = size * 10 + (size_t)(*key - '0')) > n)
				return false;
		if (key == p || key == stop || *key != ' ' ||
		    size < (size_t)(key - p) + 3 || p[size - 1] != '\n')
			return false;
		key++;
		p[size - 1] = '\0';
		if (!(value = memchr(key, '=', size - (size_t)(key - p))))
			return false;
		*value++ = '\0';
		pax_word(t, e, key, value, (size_t)(p + size - 1 - value));
		p += size;
		n -= size;
	}
	return true;
}

/* ---- An entry ---- */

static bool
gnu_sparse(struct reader *r, struct entry *e, const uint8_t *h)
{
	struct tar *t = r->state;
	uint8_t more[BLOCK];
	int count = 4;
	bool goes_on = h[482];
	const uint8_t *p = h + 386;
	uint64_t sum = 0;

	t->real_size = (uint64_t)number(h + 483, 12);
	t->has_real_size = true;
	for (;;) {
		for (int i = 0; i < count; i++, p += 24) {
			uint64_t at, n;

			if (!p[0] && !p[12])
				break;
			at = (uint64_t)number(p, 12);
			n = (uint64_t)number(p + 12, 12);
			add_piece(e, at, n);
			sum += n;
		}
		if (!goes_on)
			return sum == e->size;
		if (in_read(r->in, more, BLOCK) != BLOCK)
			return false;
		p = more;
		count = 21;
		goes_on = more[504];
	}
}

/* In the words of pax, the map can be in front of the data. */
static bool
pax_sparse(struct reader *r, struct entry *e)
{
	struct tar *t = r->state;
	uint64_t sum = 0;

	if (t->sparse_major == 1) {
		char line[32];
		size_t want = 1, n, used = 0;

		t->number_count = 0;
		for (size_t i = 0; i <= want; i++) {
			int c;

			for (n = 0; (c = in_byte(r->in)) != '\n'; used++) {
				if (c < '0' || c > '9' || n == sizeof(line) - 1)
					return false;
				line[n++] = (char)c;
			}
			used++;
			line[n] = '\0';
			if (i == 0) {
				want = strtoull(line, NULL, 10) * 2;
				if (want > MOST_TEXT)
					return false;
			} else
				add_number(t, line);
		}
		n = (BLOCK - used % BLOCK) % BLOCK;
		if (used + n > t->left || in_skip(r->in, n) != n)
			return false;
		t->left -= used + n;
		e->size -= used + n;
	}
	for (size_t i = 0; i + 1 < t->number_count; i += 2) {
		add_piece(e, t->numbers[i], t->numbers[i + 1]);
		sum += t->numbers[i + 1];
	}
	if (t->sparse_name)
		set_text(&e->path, t->sparse_name);
	return sum == e->size;
}

/* A hard link may say how big the file is without having the data: what follows is
 * then the next head, or the end. */
static bool
data_follows(struct reader *r)
{
	struct in *in = r->in;

	return in_look(in, BLOCK) && !checksum_fits(in->p) && !is_zero(in->p, BLOCK);
}

static void
inherit(struct tar *t, struct entry *e)
{
	struct entry *a = &t->all;
	struct { char **to, *from; } texts[] = {
		{ &e->path, a->path }, { &e->link, a->link }, { &e->uname, a->uname },
		{ &e->gname, a->gname }, { &e->fflags, a->fflags }
	};

	for (size_t i = 0; i < KNOWN(texts); i++)
		if (texts[i].from)
			set_text(texts[i].to, texts[i].from);
	e->mtime = a->mtime;
	e->atime = a->atime;
	e->ctime = a->ctime;
	e->uid = a->uid;
	e->gid = a->gid;
}

static int
tar_next(struct reader *r, struct entry *e)
{
	struct tar *t = r->state;
	struct in *in = r->in;
	bool pax = false;
	char *long_path = NULL, *long_link = NULL;
	int result = -1;

	if (in_skip(in, t->left + t->pad) != t->left + t->pad)
		goto cut;
	t->left = t->pad = t->at = t->piece = 0;
	t->sparse_major = 0;
	t->has_real_size = false;
	t->number_count = 0;
	free(t->sparse_name);
	t->sparse_name = NULL;
	e->uid = e->gid = -1;
	inherit(t, e);

	for (;;) {
		uint8_t h[BLOCK];
		uint64_t size;
		int64_t v;
		bool ustar, gnu;
		char kind;

		if (!in_look(in, BLOCK)) {
			/* Some leave out the blocks at the end. */
			if (!in->n && !in->error) {
				r->end = in_place(in);
				result = 0;
				goto out;
			}
			goto cut;
		}
		memcpy(h, in->p, BLOCK);
		if (is_zero(h, BLOCK)) {
			r->end = in_place(in);
			in_pass(in, BLOCK);
			if (set.ignore_zeros)
				continue;
			if (in_look(in, BLOCK) && is_zero(in->p, BLOCK))
				in_pass(in, BLOCK);
			result = 0;
			goto out;
		}
		if (!checksum_fits(h)) {
			r->error = "it's damaged, or it isn't a tar archive";
			goto out;
		}
		in_pass(in, BLOCK);
		kind = (char)h[156];
		v = number(h + 124, 12);
		if (v < 0 || v > INT64_MAX - BLOCK) {
			r->error = "it's damaged: a file can't be that big";
			goto out;
		}
		size = (uint64_t)v;

		if (strchr("xXgLK", kind) && kind) {
			char *p;

			if (size > MOST_TEXT) {
				r->error = "it's damaged: it says too much about a file";
				goto out;
			}
			p = get(size + 1);
			if (in_read(in, p, size) != size ||
			    in_skip(in, -size % BLOCK) != -size % BLOCK) {
				free(p);
				goto cut;
			}
			if (kind == 'L') {
				free(long_path);
				long_path = p;
				continue;
			}
			if (kind == 'K') {
				free(long_link);
				long_link = p;
				continue;
			}
			pax = true;
			if (!pax_read(t, kind == 'g' ? &t->all : e, p, size))
				complain("a description in this archive is damaged");
			free(p);
			if (kind == 'g')
				inherit(t, e);
			continue;
		}
		if (strchr("VMDNA", kind) && kind) {
			/* Notes of other programs: the name of a tape, and such */
			if (kind == 'D') {
				size = (size + BLOCK - 1) / BLOCK * BLOCK;
				if (in_skip(in, size) != size)
					goto cut;
				kind = '5';
				to_le(h + 124, 0, 8);
				size = 0;
			} else {
				size = (size + BLOCK - 1) / BLOCK * BLOCK;
				if (in_skip(in, size) != size)
					goto cut;
				continue;
			}
		}

		t->any = true;
		gnu = !memcmp(h + 257, "ustar  ", 8);
		ustar = !memcmp(h + 257, "ustar", 5) && !gnu;
		if (!e->has_size)
			e->size = size;
		size = e->size;
		e->mode = (mode_t)number(h + 100, 8) & ALLPERMS;
		if (e->uid < 0)
			e->uid = number(h + 108, 8);
		if (e->gid < 0)
			e->gid = number(h + 116, 8);
		if (!e->mtime.set)
			e->mtime = (struct stamp){ number(h + 136, 12), 0, true };
		if (ustar || gnu) {
			if (!e->uname && h[265])
				e->uname = field(h + 265, 32);
			if (!e->gname && h[297])
				e->gname = field(h + 297, 32);
			if (!e->major && !e->minor) {
				e->major = (uint32_t)number(h + 329, 8);
				e->minor = (uint32_t)number(h + 337, 8);
			}
		}
		if (long_path) {
			free(e->path);
			e->path = long_path;
			long_path = NULL;
		} else if (!e->path) {
			/* star has times at the end of this. */
			size_t n = !memcmp(h + 508, "tar", 4) ? 131 : 155;
			char *name = field(h, 100), *before = field(h + 345, n);

			if (ustar && *before)
				e->path = text("%s/%s", before, name);
			else
				e->path = copy(name);
			free(name);
			free(before);
		}
		if (long_link) {
			free(e->link);
			e->link = long_link;
			long_link = NULL;
		} else if (!e->link && h[157])
			e->link = field(h + 157, 100);

		t->left = size;
		t->pad = -size % BLOCK;
		e->has_size = true;
		switch (kind) {
		case '1':
			e->hard = true;
			e->mode |= S_IFREG;
			if (size && !pax && !data_follows(r))
				t->left = t->pad = 0;
			if (!t->left) {
				e->size = 0;
				e->has_size = false;
			}
			break;
		case '2': e->mode |= S_IFLNK; break;
		case '3': e->mode |= S_IFCHR; break;
		case '4': e->mode |= S_IFBLK; break;
		case '5': e->mode |= S_IFDIR; break;
		case '6': e->mode |= S_IFIFO; break;
		default: {
			size_t n = strlen(e->path);

			/* Before there were kinds, a / at the end made it a folder. */
			e->mode |= n && e->path[n - 1] == '/' ? S_IFDIR : S_IFREG;
		}
		}
		if (e->hard && !e->link) {
			r->error = "it's damaged: a link leads nowhere";
			goto out;
		}
		if (!e->hard && !S_ISLNK(e->mode)) {
			free(e->link);
			e->link = NULL;
		}
		if (S_ISLNK(e->mode) || S_ISCHR(e->mode) || S_ISBLK(e->mode) ||
		    S_ISFIFO(e->mode)) {
			/* These have no data, but a few write the size. */
			e->size = 0;
			if (size && !data_follows(r))
				t->left = t->pad = 0;
		}
		if (S_ISDIR(e->mode))
			e->size = 0;
		if (kind == 'S' ? !gnu_sparse(r, e, h) : (t->sparse_major ||
		    t->number_count) && !pax_sparse(r, e)) {
			r->error = in->error ? in->error :
			    "it's damaged: the holes of a file don't fit";
			goto out;
		}
		if (t->has_real_size)
			e->size = t->real_size;
		if (e->pieces) {
			uint64_t last = 0;

			for (size_t i = 0; i < e->piece_count; i++) {
				struct piece *k = &e->pieces[i];

				if (k->at < last || k->at > INT64_MAX ||
				    k->n > INT64_MAX - k->at ||
				    k->at + k->n > e->size) {
					r->error = "it's damaged: the holes of a "
					    "file don't fit";
					goto out;
				}
				last = k->at + k->n;
			}
		}
		r->format = gnu ? "GNU tar" : pax ? "POSIX pax interchange" : ustar ?
		    "POSIX ustar" : "tar (non-POSIX)";
		t->now = e;
		result = 1;
		goto out;
	}
cut:
	r->error = in->error ? in->error : "the end is missing";
out:
	free(long_path);
	free(long_link);
	return result;
}

static ssize_t
tar_data(struct reader *r, const uint8_t **p, uint64_t *at)
{
	struct tar *t = r->state;
	struct entry *e = t->now;
	struct in *in = r->in;
	uint64_t want = t->left;
	size_t n;

	if (e->pieces) {
		while (t->piece < e->piece_count && t->at == e->pieces[t->piece].n) {
			t->piece++;
			t->at = 0;
		}
		want = t->piece < e->piece_count ? e->pieces[t->piece].n - t->at : 0;
		if (want > t->left)
			want = t->left;
	}
	if (!want)
		return 0;
	if (!in->n && !in_next(in)) {
		r->error = in->error ? in->error : "the end is missing";
		return -1;
	}
	n = in->n < want ? in->n : (size_t)want;
	*p = in->p;
	*at = (e->pieces ? e->pieces[t->piece].at : 0) + t->at;
	t->at += n;
	t->left -= n;
	in_pass(in, n);
	return (ssize_t)n;
}

static void
tar_close(struct reader *r)
{
	struct tar *t = r->state;

	entry_clear(&t->all);
	free(t->sparse_name);
	free(t->numbers);
	free(t);
}

bool
tar_open(struct reader *r)
{
	struct in *in = r->in;
	struct tar *t;

	if (!in_look(in, BLOCK) || (!checksum_fits(in->p) &&
	    !(is_zero(in->p, BLOCK) && (!in_look(in, BLOCK * 2) ||
	    is_zero(in->p, BLOCK * 2) || set.ignore_zeros))))
		return false;
	t = r->state = get(sizeof(*t));
	t->all.uid = t->all.gid = -1;
	r->format = "tar";
	r->next = tar_next;
	r->data = tar_data;
	r->close = tar_close;
	return true;
}
