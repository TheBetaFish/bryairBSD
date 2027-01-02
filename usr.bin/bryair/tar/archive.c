/* SPDX-License-Identifier: 0BSD */
#include <errno.h>
#include <iconv.h>
#include <stdlib.h>

#include "archive.h"

struct settings set = { .level = -1, .threads = 1 };

void
set_text(char **to, const char *s)
{
	char *new = s ? copy(s) : NULL;

	free(*to);
	*to = new;
}

void
entry_note(struct entry *e, const char *name, const void *p, size_t n)
{
	struct note **at = &e->notes, *new;

	while (*at && strcmp((*at)->name, name))
		at = &(*at)->next;
	if ((new = *at))
		free(new->p);
	else {
		new = *at = get(sizeof(*new));
		new->name = copy(name);
	}
	new->p = (uint8_t *)copy_n(p, n);
	new->n = n;
}

void
entry_clear(struct entry *e)
{
	free(e->path);
	free(e->link);
	free(e->uname);
	free(e->gname);
	free(e->fflags);
	for (int i = 0; i < ACL_KINDS; i++)
		free(e->acl[i]);
	while (e->notes) {
		struct note *next = e->notes->next;

		free(e->notes->name);
		free(e->notes->p);
		free(e->notes);
		e->notes = next;
	}
	free(e->pieces);
	memset(e, 0, sizeof(*e));
}

static struct slot *
slot_for(const struct table *t, const char *key)
{
	uint32_t at = 2166136261;	/* FNV-1a */

	for (const char *p = key; *p; p++)
		at = (at ^ (uint8_t)*p) * 16777619;
	for (;; at++) {
		struct slot *s = &t->slot[at & (t->room - 1)];

		if (!s->key || !strcmp(s->key, key))
			return s;
	}
}

struct slot *
table_at(struct table *t, const char *key)
{
	struct slot *s;

	if (t->count * 2 >= t->room) {
		struct table old = *t;

		t->room = old.room ? old.room * 2 : 64;
		t->slot = get(t->room * sizeof(*t->slot));
		for (size_t i = 0; i < old.room; i++)
			if (old.slot[i].key)
				*slot_for(t, old.slot[i].key) = old.slot[i];
		free(old.slot);
	}
	s = slot_for(t, key);
	if (!s->key) {
		s->key = copy(key);
		t->count++;
	}
	return s;
}

void
table_clear(struct table *t)
{
	for (size_t i = 0; i < t->room; i++) {
		free(t->slot[i].key);
		free(t->slot[i].s);
	}
	free(t->slot);
	memset(t, 0, sizeof(*t));
}

char *
to_utf8(const char *s, size_t n, const char *charset)
{
	size_t room = n * 4 + 4, left = room;
	char *out, *to, *in = (char *)(uintptr_t)s;
	iconv_t c;

	if (!charset || (c = iconv_open("UTF-8", charset)) == (iconv_t)-1)
		return copy_n(s, n);
	to = out = get(room + 1);
	while (n && iconv(c, &in, &n, &to, &left) == (size_t)-1) {
		if (!left || !n)
			break;
		*to++ = '?';
		left--;
		in++;
		n--;
	}
	(void)iconv_close(c);
	return out;
}

/* ---- Anything ---- */

static int
raw_next(struct reader *r, struct entry *e)
{
	if (r->state)
		return 0;
	r->state = r;
	e->path = copy("data");
	e->mode = S_IFREG | 0644;
	return 1;
}

static ssize_t
raw_data(struct reader *r, const uint8_t **p, uint64_t *at)
{
	struct in *in = r->in;
	size_t n;

	if (!in->n && !in_next(in)) {
		r->error = in->error;
		return in->error ? -1 : 0;
	}
	*at = in_place(in);
	*p = in->p;
	n = in->n;
	in_pass(in, n);
	return (ssize_t)n;
}

struct reader *
reader_open(struct in *in, bool raw)
{
	static bool (*const known[])(struct reader *) = {
		zip_open, seven_open, cpio_open, ar_open, mtree_open, iso_open,
		tar_open
	};
	static const struct { const char *mark; size_t n; const char *name, *how; }
	    others[] = {
		{ "Rar!\x1a\a", 6, "a RAR archive", "install 7-zip" },
		{ "MSCF\0\0\0\0", 8, "a Windows cabinet", "install cabextract" },
		{ "xar!", 4, "a xar archive", "install xar" },
	};
	struct reader *r = get(sizeof(*r));

	r->in = in;
	(void)in_look(in, 512);
	for (size_t i = 0; i < KNOWN(known); i++)
		if (known[i](r))
			return r;
	if (raw) {
		r->format = "raw";
		r->next = raw_next;
		r->data = raw_data;
		return r;
	}
	if (in->error)
		r->error = in->error;
	else if (!in->n && !in->done) {	/* An empty one is one without files. */
		r->format = "empty";
		r->next = raw_next;
		r->state = r;
		return r;
	} else
		r->error = "this isn't an archive of a kind that's known here";
	for (size_t i = 0; i < KNOWN(others); i++)
		if (in->n >= others[i].n && !memcmp(in->p, others[i].mark,
		    others[i].n))
			r->error = text("it's %s, which another program is for: %s",
			    others[i].name, others[i].how);
	return r;
}

void
reader_close(struct reader *r)
{
	if (r->close)
		r->close(r);
	in_close(r->in);
	free(r);
}

/* ---- Writing ---- */

struct writer *
writer_open(struct out *out, const char *format)
{
	static const struct { const char *name, *kind; void (*make)(struct writer *); }
	    known[] = {
		{ "pax restricted", "paxr", tar_make }, { "paxr", "paxr", tar_make },
		{ "rpax", "paxr", tar_make }, { "pax", "pax", tar_make },
		{ "posix", "pax", tar_make }, { "ustar", "ustar", tar_make },
		{ "gnutar", "gnu", tar_make }, { "gnu", "gnu", tar_make },
		{ "v7tar", "v7", tar_make }, { "v7", "v7", tar_make },
		{ "oldtar", "v7", tar_make },
		{ "cpio", "odc", cpio_make }, { "odc", "odc", cpio_make },
		{ "newc", "newc", cpio_make }, { "bin", "bin", cpio_make },
		{ "pwb", "pwb", cpio_make },
		{ "zip", "zip", zip_make }, { "7zip", "7zip", seven_make },
		{ "arbsd", "bsd", ar_make }, { "ar", "bsd", ar_make },
		{ "argnu", "gnu", ar_make }, { "arsvr4", "gnu", ar_make },
	};
	struct writer *w = get(sizeof(*w));

	w->out = out;
	for (size_t i = 0; i < KNOWN(known); i++)
		if (!strcmp(format, known[i].name)) {
			w->kind = known[i].kind;
			known[i].make(w);
			return w;
		}
	die("there's no format \"%s\" here. There are: pax, ustar, gnutar, v7, "
	    "cpio, newc, zip, 7zip, ar", format);
}

void
writer_close(struct writer *w)
{
	w->close(w);
	out_finish(w->out);
	free(w->state);
	free(w);
}
