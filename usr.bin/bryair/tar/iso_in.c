/* SPDX-License-Identifier: 0BSD */
/* Reading pictures of CDs and DVDs: ISO 9660 (ECMA-119), with the longer names and the
 * permissions of Rock Ridge, or the longer names of Joliet */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "archive.h"

enum { SECTOR = 2048, DEEP = 128, MOST_FOLDER = 1 << 28 };

struct level {
	char *path;
	uint8_t *list;			/* All that's in this folder */
	size_t at, size;
	uint32_t where;
};

struct iso {
	struct level level[DEEP];
	int deep;
	bool rock, joliet, started;
	size_t skip;			/* before what Rock Ridge has to say */
	uint32_t root, root_size;
	struct piece *piece;		/* of the file */
	size_t pieces, piece_now;
	uint64_t at, left;
	bool versions;			/* Names end in ";1" */
	struct table same;
};

static bool
read_at(struct in *in, uint64_t at, void *to, size_t n)
{
	return in_seek(in, at) && in_read(in, to, n) == n;
}

/* ---- Rock Ridge ---- */

static struct stamp
short_time(const uint8_t *p)
{
	struct tm tm = { .tm_year = p[0], .tm_mon = p[1] - 1, .tm_mday = p[2],
	    .tm_hour = p[3], .tm_min = p[4], .tm_sec = p[5] };

	return (struct stamp){ (int64_t)timegm(&tm) - (int8_t)p[6] * 15 * 60, 0,
	    p[1] > 0 };
}

static void
add_text(char **to, const uint8_t *p, size_t n)
{
	size_t have = *to ? strlen(*to) : 0;

	*to = get_more(*to, have + n + 1);
	memcpy(*to + have, p, n);
	(*to)[have + n] = '\0';
}

struct rock {
	char *name, *link;
	bool name_goes_on, part_goes_on, has_mode, hidden;
	uint32_t moved;			/* Where this folder really is */
};

static void
rock_read(struct reader *r, struct entry *e, struct rock *k, const uint8_t *p, size_t n,
    int deep)
{
	uint8_t *more = NULL;
	uint64_t more_at = 0;
	size_t more_size = 0;

	while (n >= 4 && p[2] >= 4 && p[2] <= n) {
		size_t size = p[2];
#define TWO(a, b) ((a) << 8 | (b))

		switch (TWO(p[0], p[1])) {
		case TWO('C', 'E'):		/* There's more elsewhere. */
			if (size >= 28) {
				more_at = (uint64_t)le32(p + 4) * SECTOR + le32(p + 12);
				more_size = le32(p + 20);
			}
			break;
		case TWO('N', 'M'):
			if (size >= 5 && !(p[4] & 6)) {
				add_text(&k->name, p + 5, size - 5);
				k->name_goes_on = p[4] & 1;
			}
			break;
		case TWO('P', 'X'):
			if (size >= 36) {
				e->mode = (mode_t)le32(p + 4);
				e->links = le32(p + 12);
				e->uid = le32(p + 20);
				e->gid = le32(p + 28);
				k->has_mode = true;
			}
			break;
		case TWO('P', 'N'):
			if (size >= 20) {
				uint32_t high = le32(p + 4), low = le32(p + 12);

				e->major = high ? high : low >> 8;
				e->minor = high ? low : low & 255;
			}
			break;
		case TWO('T', 'F'): {
			struct stamp *to[4] = { &e->btime, &e->mtime, &e->atime,
			    &e->ctime };
			const uint8_t *q = p + 5, *end = p + size;

			if (size < 5 || p[4] & 0x80)
				break;		/* The long form is hardly used. */
			for (int i = 0; i < 4; i++)
				if (p[4] >> i & 1 && end - q >= 7) {
					*to[i] = short_time(q);
					q += 7;
				}
			break;
		}
		case TWO('S', 'L'):		/* Where a link leads, in parts */
			for (size_t i = 5; i + 2 <= size;) {
				size_t len = p[i + 1];
				int how = p[i];

				if (i + 2 + len > size)
					break;
				if (k->link && !k->part_goes_on &&
				    strcmp(k->link, "/"))
					add_text(&k->link, (const uint8_t *)"/", 1);
				if (how & 2)
					add_text(&k->link, (const uint8_t *)".", 1);
				else if (how & 4)
					add_text(&k->link, (const uint8_t *)"..", 2);
				else if (how & 8) {
					if (!k->link)
						add_text(&k->link,
						    (const uint8_t *)"/", 1);
				} else
					add_text(&k->link, p + i + 2, len);
				k->part_goes_on = how & 1;
				i += 2 + len;
			}
			break;
		case TWO('C', 'L'):
			if (size >= 12)
				k->moved = le32(p + 4);
			break;
		case TWO('R', 'E'):
			k->hidden = true;
			break;
		case TWO('S', 'T'):
			n = size;
			break;
		}
		p += size;
		n -= size;
	}
	if (more_size && more_size <= 1 << 16 && deep < 32) {
		more = get(more_size);
		if (read_at(r->in, more_at, more, more_size))
			rock_read(r, e, k, more, more_size, deep + 1);
		free(more);
	}
}

/* ---- Folders ---- */

static bool
enter(struct reader *r, char *path, uint32_t at, uint64_t size)
{
	struct iso *z = r->state;
	struct level *l;

	for (int i = 0; i < z->deep; i++)
		if (z->level[i].where == at)
			goto bad;
	if (z->deep == DEEP || size > MOST_FOLDER)
		goto bad;
	l = &z->level[z->deep++];
	*l = (struct level){ path, get((size_t)size), 0, (size_t)size, at };
	if (read_at(r->in, (uint64_t)at * SECTOR, l->list, l->size))
		return true;
	r->error = r->in->error ? r->in->error : "the end is missing";
	return false;
bad:
	free(path);
	r->error = "it's damaged";
	return false;
}

static char *
plain_name(const struct iso *z, const uint8_t *p, size_t n)
{
	char *s;

	if (z->joliet) {
		s = to_utf8((const char *)p, n, "UTF-16BE");
		n = strlen(s);
	} else
		s = copy_n((const char *)p, n);
	if (n > 2 && s[n - 2] == ';') {
		s[n -= 2] = '\0';
		if (!z->joliet && s[n - 1] == '.')
			s[n - 1] = '\0';
	}
	return s;
}

static int
iso_next(struct reader *r, struct entry *e)
{
	struct iso *z = r->state;

	if (!z->started) {
		z->started = true;
		if (!enter(r, copy(""), z->root, z->root_size))
			return -1;
	}
	while (z->deep) {
		struct level *l = &z->level[z->deep - 1];
		const uint8_t *p = l->list + l->at, *name;
		struct rock k = { 0 };
		size_t size, name_size, start;
		uint32_t where;
		char *s;
		bool first;

		if (l->at >= l->size) {
			free(l->path);
			free(l->list);
			z->deep--;
			continue;
		}
		size = *p;
		if (!size) {		/* None reaches over the end of a sector. */
			l->at = (l->at / SECTOR + 1) * SECTOR;
			continue;
		}
		if (size < 34 || size > l->size - l->at || (name_size = p[32]) + 33 >
		    size) {
			r->error = "it's damaged";
			return -1;
		}
		first = l->at == 0 && z->deep == 1;
		l->at += size;
		name = p + 33;
		if (name_size == 1 && *name <= 1 && !first)
			continue;	/* The folder itself, and the one above it */
		where = le32(p + 2) + p[1];
		e->uid = e->gid = 0;
		e->has_size = true;
		e->size = le32(p + 10);
		e->mtime = short_time(p + 18);
		e->mode = p[25] & 2 ? S_IFDIR | 0555 : S_IFREG | 0444;
		start = (33 + name_size + 1) / 2 * 2 + z->skip;
		if (first)
			start = 34;
		if (z->rock && start < size)
			rock_read(r, e, &k, p + start, size - start, 0);
		z->pieces = z->piece_now = 0;
		z->at = 0;
		for (;;) {		/* A big file is in several. */
			z->piece = get_more(z->piece, (z->pieces + 1) *
			    sizeof(*z->piece));
			z->piece[z->pieces++] = (struct piece){
			    ((uint64_t)le32(p + 2) + p[1]) * SECTOR, le32(p + 10) };
			if (!(p[25] & 0x80) || l->at >= l->size)
				break;
			p = l->list + l->at;
			if (*p < 34 || *p > l->size - l->at)
				break;
			l->at += *p;
			e->size += le32(p + 10);
		}
		if (k.hidden) {
			free(k.name);
			free(k.link);
			entry_clear(e);
			continue;
		}
		if (!(e->mode & S_IFMT))
			e->mode |= p[25] & 2 ? S_IFDIR : S_IFREG;
		s = first ? copy(".") : k.name ? k.name : plain_name(z, name,
		    name_size);
		if (first)
			free(k.name);
		e->path = *l->path ? text("%s/%s", l->path, s) : copy(s);
		free(s);
		if (!*e->path || strchr(e->path + strlen(l->path) + (*l->path != 0),
		    '/')) {
			r->error = "it's damaged";
			free(k.link);
			return -1;
		}
		if (k.moved) {
			uint8_t self[34];

			e->mode = (e->mode & ALLPERMS) | S_IFDIR;
			if (!read_at(r->in, (uint64_t)k.moved * SECTOR, self, 34)) {
				r->error = "the end is missing";
				return -1;
			}
			where = k.moved;
			z->piece[0].n = le32(self + 10);
		}
		if (S_ISLNK(e->mode))
			e->link = k.link ? k.link : copy("");
		else
			free(k.link);
		z->left = S_ISREG(e->mode) ? e->size : 0;
		if (S_ISDIR(e->mode)) {
			if (!first && !enter(r, copy(e->path), where, z->piece[0].n))
				return -1;
			e->size = 0;
		} else if (S_ISREG(e->mode) && e->size && e->links > 1) {
			/* Names for the same data are one file. */
			char key[16];
			struct slot *known;

			(void)snprintf(key, sizeof(key), "%x", where);
			known = table_at(&z->same, key);
			if (!known->s)
				known->s = copy(e->path);
			else {
				e->link = copy(known->s);
				e->hard = true;
				e->has_size = false;
				e->size = z->left = 0;
			}
		} else if (!S_ISREG(e->mode))
			e->size = 0;
		return 1;
	}
	return 0;
}

static ssize_t
iso_data(struct reader *r, const uint8_t **p, uint64_t *at)
{
	struct iso *z = r->state;
	struct in *in = r->in;
	struct piece *k;
	size_t n;

	if (!z->left)
		return 0;
	while (z->piece_now < z->pieces && !z->piece[z->piece_now].n)
		z->piece_now++;
	if (z->piece_now == z->pieces)
		return 0;
	k = &z->piece[z->piece_now];
	if (!in_seek(in, k->at) || (!in->n && !in_next(in))) {
		r->error = in->error ? in->error : "the end is missing";
		return -1;
	}
	n = in->n < k->n ? in->n : (size_t)k->n;
	*p = in->p;
	*at = z->at;
	in_pass(in, n);
	z->at += n;
	z->left -= n;
	k->at += n;
	k->n -= n;
	return (ssize_t)n;
}

static void
iso_close(struct reader *r)
{
	struct iso *z = r->state;

	while (z->deep) {
		free(z->level[--z->deep].path);
		free(z->level[z->deep].list);
	}
	table_clear(&z->same);
	free(z->piece);
	free(z);
}

bool
iso_open(struct reader *r)
{
	struct in *in = r->in;
	uint8_t s[SECTOR], self[SECTOR];
	struct iso *z;
	uint32_t joliet = 0, joliet_size = 0;

	/* It starts with 16 sectors of nothing, or something to boot from. */
	if (!in_look(in, 17 * SECTOR) || memcmp(in->p + 16 * SECTOR + 1, "CD001", 5))
		return false;
	r->in = in = in_seekable(in);
	z = r->state = get(sizeof(*z));
	r->format = "ISO9660";
	r->next = iso_next;
	r->data = iso_data;
	r->close = iso_close;
	for (uint32_t i = 16; i < 64; i++) {
		if (!read_at(in, (uint64_t)i * SECTOR, s, SECTOR) ||
		    memcmp(s + 1, "CD001", 5) || s[0] == 255)
			break;
		if (s[0] == 1 && !z->root) {
			z->root = le32(s + 158);
			z->root_size = le32(s + 166);
		} else if (s[0] == 2 && s[88] == '%' && s[89] == '/' &&
		    strchr("@CE", s[90]) && s[90]) {
			joliet = le32(s + 158);
			joliet_size = le32(s + 166);
		}
	}
	if (!z->root || !read_at(in, (uint64_t)z->root * SECTOR, self, SECTOR)) {
		r->error = in->error ? in->error : "it's damaged";
		return true;
	}
	/* "SP" says that there's more in each entry. */
	if (!set.no_rock && self[0] >= 41 && !memcmp(self + 34, "SP\7\1\xbe\xef", 6)) {
		z->rock = true;
		z->skip = self[40];
		r->format = "ISO9660 with Rockridge extensions";
	} else if (joliet && !set.no_joliet) {
		z->joliet = true;
		z->root = joliet;
		z->root_size = joliet_size;
		r->format = "ISO9660 with Joliet extensions";
	}
	return true;
}
