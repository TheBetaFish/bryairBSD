/* SPDX-License-Identifier: 0BSD */
/* Writing cpio and ar archives */
#include <stdio.h>
#include <stdlib.h>

#include "archive.h"

/* ---- cpio ---- */

struct cpio {
	struct table known;		/* The number of each file */
	uint64_t last;
	size_t pad, align;
};

static void
cpio_head(struct writer *w, const struct entry *e, const char *path, uint64_t ino,
    uint64_t size)
{
	struct cpio *c = w->state;
	size_t n = strlen(path) + 1, head;
	uint64_t links = e->links ? e->links : 1;
	char s[120];
	bool dev = S_ISCHR(e->mode) || S_ISBLK(e->mode);

#define LOW(v, bits) ((unsigned)((uint64_t)(v) & ((UINT64_C(1) << (bits)) - 1)))
	if (!strcmp(w->kind, "odc")) {
		head = (size_t)snprintf(s, sizeof(s),
		    "070707%06o%06o%06o%06o%06o%06o%06o%011jo%06o%011jo",
		    LOW(e->dev, 18), LOW(ino, 18), LOW(e->mode, 18), LOW(e->uid, 18),
		    LOW(e->gid, 18), LOW(links, 18), dev ? LOW(e->major << 8 |
		    (e->minor & 255), 18) : 0, (uintmax_t)(e->mtime.s < 0 ? 0 :
		    e->mtime.s) & 077777777777, LOW(n, 18), (uintmax_t)size);
	} else if (!strcmp(w->kind, "newc")) {
		head = (size_t)snprintf(s, sizeof(s),
		    "070701%08X%08X%08X%08X%08X%08X%08X%08X%08X%08X%08X%08X%08X",
		    LOW(ino, 32), e->mode, LOW(e->uid, 32), LOW(e->gid, 32),
		    LOW(links, 32), LOW(e->mtime.s < 0 ? 0 : e->mtime.s, 32),
		    LOW(size, 32), 0u, LOW(e->dev, 32), dev ? e->major : 0,
		    dev ? e->minor : 0, (unsigned)n, 0u);
	} else {
		uint64_t t = (uint64_t)(e->mtime.s < 0 ? 0 : e->mtime.s);
		uint32_t mode = e->mode & 0xffff;
		uint64_t v[13] = { 070707, e->dev, ino, 0, (uint64_t)e->uid,
		    (uint64_t)e->gid, links, dev ? e->major << 8 | (e->minor & 255) : 0,
		    t >> 16, t, n, size >> 16, size };

		/* A plain file had no kind in the first Unix. */
		v[3] = !strcmp(w->kind, "pwb") && S_ISREG(e->mode) ? mode &
		    ~(uint32_t)S_IFMT : mode;
		for (int i = 0; i < 13; i++)
			to_le((uint8_t *)s + i * 2, v[i], 2);
		head = 26;
	}
	out_write(w->out, s, head);
	out_write(w->out, path, n);
	out_zeros(w->out, -(head + n) % c->align);
	c->pad = -(size_t)size % c->align;
}

static bool
cpio_entry(struct writer *w, struct entry *e)
{
	struct cpio *c = w->state;
	uint64_t size = S_ISLNK(e->mode) ? strlen(e->link) : has_data(e) ? e->size : 0;
	uint64_t most = !strcmp(w->kind, "odc") ? 077777777777 : !strcmp(w->kind,
	    "newc") ? UINT32_MAX : INT32_MAX;
	uint64_t ino;
	char *path = copy(e->path);
	size_t n = strlen(path);

	while (n > 1 && path[n - 1] == '/')
		path[--n] = '\0';
	if (size > most) {
		complain("%s: it's too big for this format", e->path);
		free(path);
		return false;
	}
	if ((S_ISSOCK(e->mode) || S_ISFIFO(e->mode)) && c->align == 2) {
		complain("%s: this old format has no pipes and sockets", e->path);
		free(path);
		return false;
	}
	/* Each gets its own number here; names for the same file, the same one. */
	if (e->hard) {
		struct slot *s = table_at(&c->known, e->link);

		if (!s->n)
			s->n = ++c->last;
		ino = s->n;
		if (e->links < 2)
			e->links = 2;
	} else
		ino = ++c->last;
	if (!e->hard && !S_ISDIR(e->mode) && e->links != 1) {
		table_at(&c->known, e->path)->n = ino;
		if (!e->links)		/* Perhaps there are more. */
			e->links = S_ISREG(e->mode) ? 2 : 1;
	}
	cpio_head(w, e, path, ino, size);
	free(path);
	if (S_ISLNK(e->mode)) {
		out_write(w->out, e->link, size);
		out_zeros(w->out, c->pad);
		c->pad = 0;
	}
	return true;
}

static void
plain_data(struct writer *w, const uint8_t *p, size_t n)
{
	out_write(w->out, p, n);
}

static void
cpio_end(struct writer *w)
{
	struct cpio *c = w->state;

	out_zeros(w->out, c->pad);
	c->pad = 0;
}

static void
cpio_close(struct writer *w)
{
	struct cpio *c = w->state;
	struct entry e = { .links = 1 };

	cpio_head(w, &e, "TRAILER!!!", 0, 0);
	table_clear(&c->known);
}

void
cpio_make(struct writer *w)
{
	struct cpio *c = w->state = get(sizeof(*c));

	c->align = !strcmp(w->kind, "odc") ? 1 : !strcmp(w->kind, "newc") ? 4 : 2;
	w->entry = cpio_entry;
	w->data = plain_data;
	w->end = cpio_end;
	w->close = cpio_close;
	w->links = true;
	w->each = strcmp(w->kind, "newc") != 0;
}

/* ---- ar ---- */

static bool
ar_entry(struct writer *w, struct entry *e)
{
	const char *name = strrchr(e->path, '/');
	bool gnu = !strcmp(w->kind, "gnu");
	char s[80], field[17];
	size_t n, more = 0;

	name = name ? name + 1 : e->path;
	n = strlen(name);
	if (!S_ISREG(e->mode) || !n) {
		complain("%s: this format has only plain files", e->path);
		return false;
	}
	if (!w->out->n)
		out_write(w->out, "!<arch>\n", 8);
	if (n > (gnu ? 15 : 16) || (!gnu && strchr(name, ' '))) {
		if (gnu) {
			complain("%s: the name is too long for this format: use arbsd",
			    e->path);
			return false;
		}
		more = n;
		(void)snprintf(field, sizeof(field), "#1/%zu", n);
	} else
		(void)snprintf(field, sizeof(field), "%s%s", name, gnu ? "/" : "");
	n = (size_t)snprintf(s, sizeof(s), "%-16s%-12jd%-6u%-6u%-8o%-10ju`\n", field,
	    (intmax_t)e->mtime.s, (unsigned)e->uid % 1000000, (unsigned)e->gid %
	    1000000, e->mode, (uintmax_t)(e->size + more));
	if (n != 60) {
		complain("%s: it's too big for this format", e->path);
		return false;
	}
	out_write(w->out, s, n);
	out_write(w->out, name, more);
	return true;
}

static void
ar_end(struct writer *w)
{
	if (w->out->n & 1)
		out_write(w->out, "\n", 1);
}

static void
ar_close(struct writer *w)
{
	if (!w->out->n)
		out_write(w->out, "!<arch>\n", 8);
}

void
ar_make(struct writer *w)
{
	w->entry = ar_entry;
	w->data = plain_data;
	w->end = ar_end;
	w->close = ar_close;
}
