/* SPDX-License-Identifier: 0BSD */
/* Reading cpio archives in all their forms, and those of ar(1), which Debian's packages
 * are */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

#include "archive.h"

/* ---- cpio ---- */

struct cpio {
	uint64_t left;
	size_t pad;
	uint64_t at;
	/* Files that have more than one name */
	struct table same;
};

enum form { ODC, NEWC, AFIO, LITTLE, BIG, NONE };

static enum form
cpio_form(const struct in *in)
{
	const uint8_t *p = in->p;

	if (in->n >= 76 && !memcmp(p, "070707", 6))
		return ODC;
	if (in->n >= 110 && (!memcmp(p, "070701", 6) || !memcmp(p, "070702", 6)))
		return NEWC;
	if (in->n >= 116 && !memcmp(p, "070727", 6))
		return AFIO;
	if (in->n >= 26 && p[0] == 0xc7 && p[1] == 0x71)
		return LITTLE;
	if (in->n >= 26 && p[0] == 0x71 && p[1] == 0xc7)
		return BIG;
	return NONE;
}

static uint64_t
digits(const uint8_t *p, int n, int base)
{
	uint64_t v = 0;

	for (; n--; p++) {
		int c = tolower(*p);
		int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ?
		    c - 'a' + 10 : 99;

		if (d >= base)
			break;
		v = v * (uint64_t)base + (uint64_t)d;
	}
	return v;
}

static int
cpio_next(struct reader *r, struct entry *e)
{
	struct cpio *c = r->state;
	struct in *in = r->in;
	uint64_t skipped = 0;
	size_t name_size, align = 1, head;
	enum form form;
	const uint8_t *p;

	if (in_skip(in, c->left + c->pad) != c->left + c->pad)
		goto cut;
	c->left = c->at = 0;
	(void)in_look(in, 116);
	/* A damaged part is passed over, to what looks like the next head. */
	while ((form = cpio_form(in)) == NONE) {
		if (in->n < 26) {
			if (!in->n && !skipped)
				return 0;
			goto cut;
		}
		in_pass(in, 1);
		if (++skipped > 1 << 20) {
			r->error = "it's damaged";
			return -1;
		}
		(void)in_look(in, 116);
	}
	if (skipped)
		complain("%ju bytes were passed over, as they aren't a file",
		    (uintmax_t)skipped);
	p = in->p;
	e->has_size = true;
	e->mtime.set = true;
	switch (form) {
	case ODC:
		e->dev = digits(p + 6, 6, 8);
		e->ino = digits(p + 12, 6, 8);
		e->mode = (mode_t)digits(p + 18, 6, 8);
		e->uid = (int64_t)digits(p + 24, 6, 8);
		e->gid = (int64_t)digits(p + 30, 6, 8);
		e->links = digits(p + 36, 6, 8);
		e->minor = (uint32_t)digits(p + 42, 6, 8);
		e->major = e->minor >> 8;
		e->minor &= 255;
		e->mtime.s = (int64_t)digits(p + 48, 11, 8);
		name_size = digits(p + 59, 6, 8);
		e->size = digits(p + 65, 11, 8);
		head = 76;
		r->format = "POSIX octet-oriented cpio";
		break;
	case NEWC:
		e->ino = digits(p + 6, 8, 16);
		e->mode = (mode_t)digits(p + 14, 8, 16);
		e->uid = (int64_t)digits(p + 22, 8, 16);
		e->gid = (int64_t)digits(p + 30, 8, 16);
		e->links = digits(p + 38, 8, 16);
		e->mtime.s = (int64_t)digits(p + 46, 8, 16);
		e->size = digits(p + 54, 8, 16);
		e->dev = digits(p + 62, 8, 16) << 32 | digits(p + 70, 8, 16);
		e->major = (uint32_t)digits(p + 78, 8, 16);
		e->minor = (uint32_t)digits(p + 86, 8, 16);
		name_size = digits(p + 94, 8, 16);
		head = 110;
		align = 4;
		r->format = p[5] == '2' ? "ASCII cpio (SVR4 with CRC)" :
		    "ASCII cpio (SVR4 with no CRC)";
		break;
	case AFIO:
		e->dev = digits(p + 6, 8, 16);
		e->ino = digits(p + 14, 16, 16);
		e->mode = (mode_t)digits(p + 31, 6, 8);
		e->uid = (int64_t)digits(p + 37, 8, 16);
		e->gid = (int64_t)digits(p + 45, 8, 16);
		e->links = digits(p + 53, 8, 16);
		e->minor = (uint32_t)digits(p + 61, 8, 16);
		e->major = e->minor >> 8;
		e->minor &= 255;
		e->mtime.s = (int64_t)digits(p + 69, 16, 16);
		name_size = digits(p + 86, 4, 16);
		e->size = digits(p + 99, 16, 16);
		head = 116;
		r->format = "afio large ASCII";
		break;
	default: {
		uint32_t v[13];

		for (int i = 0; i < 13; i++)
			v[i] = form == LITTLE ? le16(p + i * 2) :
			    (uint32_t)p[i * 2] << 8 | p[i * 2 + 1];
		e->dev = v[1];
		e->ino = v[2];
		e->mode = (mode_t)v[3];
		e->uid = v[4];
		e->gid = v[5];
		e->links = v[6];
		e->major = v[7] >> 8;
		e->minor = v[7] & 255;
		e->mtime.s = (int64_t)v[8] << 16 | v[9];
		name_size = v[10];
		e->size = (uint64_t)v[11] << 16 | v[12];
		head = 26;
		align = 2;
		r->format = form == LITTLE ? "cpio (little-endian binary)" :
		    "cpio (big-endian binary)";
		/* The first Unix had other kinds of files: this one is in use, and
		 * what's a folder now was something else. */
		if (!(e->mode & S_IFMT))
			e->mode |= S_IFREG;
		break;
	}
	}
	if (!name_size || name_size > 1 << 20 || e->size > INT64_MAX) {
		r->error = "it's damaged";
		return -1;
	}
	if (!in_look(in, head + name_size))
		goto cut;
	e->path = copy_n((const char *)in->p + head, name_size - 1);
	in_pass(in, head + name_size);
	(void)in_skip(in, -(head + name_size) % align);
	c->left = e->size;
	c->pad = -(size_t)e->size % align;
	if (!strcmp(e->path, "TRAILER!!!")) {
		c->left = c->pad = 0;
		if (!set.ignore_zeros)
			return 0;
		entry_clear(e);
		while (in_look(in, 1) && !*in->p)
			in_pass(in, 1);
		return in->n ? cpio_next(r, e) : 0;
	}
	if (S_ISLNK(e->mode)) {
		if (e->size > 1 << 20) {
			r->error = "it's damaged";
			return -1;
		}
		e->link = get(e->size + 1);
		if (in_read(in, e->link, e->size) != e->size)
			goto cut;
		c->left = e->size = 0;
	} else if (!S_ISREG(e->mode))
		e->size = 0;
	else if (e->links > 1 && e->ino) {
		char key[48];
		struct slot *s;

		(void)snprintf(key, sizeof(key), "%jx:%jx", (uintmax_t)e->dev,
		    (uintmax_t)e->ino);
		s = table_at(&c->same, key);
		if (s->s) {
			e->hard = true;
			e->link = copy(s->s);
			e->has_size = e->size > 0;
		} else
			s->s = copy(e->path);
	}
	return 1;
cut:
	r->error = in->error ? in->error : "the end is missing";
	return -1;
}

/* For both of them */
static ssize_t
plain_data(struct reader *r, uint64_t *left, uint64_t *done, const uint8_t **p,
    uint64_t *at)
{
	struct in *in = r->in;
	size_t n;

	if (!*left)
		return 0;
	if (!in->n && !in_next(in)) {
		r->error = in->error ? in->error : "the end is missing";
		return -1;
	}
	n = in->n < *left ? in->n : (size_t)*left;
	*p = in->p;
	*at = *done;
	*done += n;
	*left -= n;
	in_pass(in, n);
	return (ssize_t)n;
}

static ssize_t
cpio_data(struct reader *r, const uint8_t **p, uint64_t *at)
{
	struct cpio *c = r->state;

	return plain_data(r, &c->left, &c->at, p, at);
}

static void
cpio_close(struct reader *r)
{
	struct cpio *c = r->state;

	table_clear(&c->same);
	free(c);
}

bool
cpio_open(struct reader *r)
{
	if (cpio_form(r->in) == NONE)
		return false;
	r->state = get(sizeof(struct cpio));
	r->next = cpio_next;
	r->data = cpio_data;
	r->close = cpio_close;
	return true;
}

/* ---- ar ---- */

struct ar {
	uint64_t left, at;
	size_t pad;
	char *names;			/* Long ones, the GNU way */
	size_t names_size;
};

static int
ar_next(struct reader *r, struct entry *e)
{
	struct ar *a = r->state;
	struct in *in = r->in;

	for (;;) {
		char h[61];
		size_t n = 16;
		char *end;

		if (in_skip(in, a->left) != a->left)
			goto cut;
		(void)in_skip(in, a->pad);
		a->left = a->at = a->pad = 0;
		if (!in_look(in, 60)) {
			if (in->n)
				goto cut;
			return 0;
		}
		memcpy(h, in->p, 60);
		h[60] = '\0';
		if (h[58] != '`' || h[59] != '\n') {
			r->error = "it's damaged";
			return -1;
		}
		in_pass(in, 60);
		h[58] = '\0';
		e->size = a->left = strtoull(h + 48, NULL, 10);
		a->pad = a->left & 1;
		h[48] = '\0';
		e->mode = (mode_t)strtoul(h + 40, NULL, 8);
		if (!(e->mode & S_IFMT))
			e->mode |= S_IFREG;
		h[40] = '\0';
		e->gid = strtoll(h + 34, NULL, 10);
		h[34] = '\0';
		e->uid = strtoll(h + 28, NULL, 10);
		h[28] = '\0';
		e->mtime = (struct stamp){ strtoll(h + 16, NULL, 10), 0, true };
		h[16] = '\0';
		while (n && h[n - 1] == ' ')
			h[--n] = '\0';
		r->format = "ar";
		if (!strcmp(h, "//") || !strcmp(h, "ARFILENAMES/")) {
			if (a->left > 1 << 26) {
				r->error = "it's damaged";
				return -1;
			}
			free(a->names);
			a->names = get(a->left + 1);
			a->names_size = a->left;
			if (in_read(in, a->names, a->left) != a->left)
				goto cut;
			a->left = 0;
			continue;
		}
		/* Lists for the linker aren't files. */
		if (!strcmp(h, "/") || !strcmp(h, "/SYM64/") ||
		    !strncmp(h, "__.SYMDEF", 9))
			continue;
		if (!strncmp(h, "#1/", 3)) {		/* The BSD way */
			size_t k = strtoul(h + 3, NULL, 10);

			if (k > a->left || k > 1 << 20) {
				r->error = "it's damaged";
				return -1;
			}
			e->path = get(k + 1);
			if (in_read(in, e->path, k) != k)
				goto cut;
			a->left -= k;
			e->size -= k;
			if (!strncmp(e->path, "__.SYMDEF", 9)) {
				free(e->path);
				e->path = NULL;
				continue;
			}
		} else if (h[0] == '/' && isdigit((unsigned char)h[1])) {
			size_t k = strtoul(h + 1, NULL, 10);

			if (!a->names || k >= a->names_size) {
				r->error = "it's damaged";
				return -1;
			}
			e->path = copy_n(a->names + k, strcspn(a->names + k, "\n"));
			if ((end = strrchr(e->path, '/')) && !end[1])
				*end = '\0';
		} else {
			if (n > 1 && h[n - 1] == '/')
				h[n - 1] = '\0';
			e->path = copy(h);
		}
		e->has_size = true;
		return 1;
	}
cut:
	r->error = in->error ? in->error : "the end is missing";
	return -1;
}

static ssize_t
ar_data(struct reader *r, const uint8_t **p, uint64_t *at)
{
	struct ar *a = r->state;

	return plain_data(r, &a->left, &a->at, p, at);
}

static void
ar_close(struct reader *r)
{
	struct ar *a = r->state;

	free(a->names);
	free(a);
}

bool
ar_open(struct reader *r)
{
	if (r->in->n < 8 || memcmp(r->in->p, "!<arch>\n", 8))
		return false;
	in_pass(r->in, 8);
	r->state = get(sizeof(struct ar));
	r->format = "ar";
	r->next = ar_next;
	r->data = ar_data;
	r->close = ar_close;
	return true;
}
