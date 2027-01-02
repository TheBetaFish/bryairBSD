/* SPDX-License-Identifier: 0BSD */
/* Writing 7z files: everything is packed together, which makes it small. The start says
 * where the end is, so what's packed has to wait in a file until all is there. */
#include <iconv.h>
#include <stdlib.h>
#include <unistd.h>

#include <lzma.h>

#include "archive.h"

struct file {
	char *path;
	uint64_t size;
	uint32_t crc, how;
	struct stamp time[3];
	bool folder;
};

struct seven {
	struct file *file;
	size_t count;
	int fd;
	struct out *pack;
	uint64_t size, packed;
	const char *kind;
	uint8_t head[8];
	size_t head_size;
};

static void
count_write(struct out *out, const uint8_t *p, size_t n)
{
	out_write(out->to, p, n);
}

static struct out *
pack_start(struct seven *z, struct out *to)
{
	lzma_options_lzma o;
	lzma_filter f[2] = { { LZMA_FILTER_LZMA2, &o }, { LZMA_VLI_UNKNOWN, NULL } };
	int level = set.level < 0 ? 6 : set.level;

	z->head_size = 0;
	if (!strcmp(z->kind, "store"))
		return to;
	if (!strcmp(z->kind, "deflate"))
		return out_deflate(to, level);
	if (!strcmp(z->kind, "bzip2"))
		return out_bzip2(to, level ? level : 1);
	if (!strcmp(z->kind, "lzma1"))
		f[0].id = LZMA_FILTER_LZMA1;
	else if (strcmp(z->kind, "lzma2"))
		die("7z files can't be packed with \"%s\" here. There are: store, "
		    "deflate, bzip2, lzma1, lzma2", z->kind);
	(void)lzma_lzma_preset(&o, (uint32_t)level);
	z->head_size = f[0].id == LZMA_FILTER_LZMA1 ? 5 : 1;
	if (lzma_properties_encode(f, z->head) != LZMA_OK)
		die("xz: it failed");
	return out_lzma_raw(to, f);
}

static bool
seven_entry(struct writer *w, struct entry *e)
{
	struct seven *z = w->state;
	struct file *f;

	if (!S_ISREG(e->mode) && !S_ISDIR(e->mode) && !S_ISLNK(e->mode)) {
		complain("%s: 7z files can't have devices, pipes, and sockets",
		    e->path);
		return false;
	}
	if (z->count % 64 == 0)
		z->file = get_more(z->file, (z->count + 64) * sizeof(*z->file));
	f = &z->file[z->count++];
	*f = (struct file){ .path = copy(e->path), .folder = S_ISDIR(e->mode),
	    .time = { e->btime, e->atime, e->mtime },
	    .how = (uint32_t)e->mode << 16 | 0x8000 | (S_ISDIR(e->mode) ? 16 : 32) |
	    (e->mode & 0222 ? 0 : 1) };
	if (f->folder && *f->path && f->path[strlen(f->path) - 1] == '/')
		f->path[strlen(f->path) - 1] = '\0';
	if (S_ISLNK(e->mode) && *e->link) {
		f->size = strlen(e->link);
		f->crc = crc32_add(0, e->link, f->size);
		out_write(z->pack, e->link, f->size);
	}
	return true;
}

static void
seven_data(struct writer *w, const uint8_t *p, size_t n)
{
	struct seven *z = w->state;
	struct file *f = &z->file[z->count - 1];

	f->size += n;
	f->crc = crc32_add(f->crc, p, n);
	out_write(z->pack, p, n);
}

static void
seven_end(struct writer *w)
{
	(void)w;
}

/* ---- The end ---- */

static void
put(struct bytes *b, int v)
{
	uint8_t c = (uint8_t)v;

	bytes_add(b, &c, 1);
}

static void
put_le(struct bytes *b, uint64_t v, int n)
{
	uint8_t c[8];

	to_le(c, v, n);
	bytes_add(b, c, (size_t)n);
}

static void
number(struct bytes *b, uint64_t v)
{
	int n = 0, first = 0;

	while (n < 8 && v >> (7 * (n + 1)))
		first |= 0x80 >> n++;
	if (n < 8)
		first |= (int)(v >> (8 * n));
	put(b, first);
	put_le(b, v, n);
}

static void
flags(struct bytes *b, const struct seven *z, bool (*is)(const struct file *),
    bool (*of)(const struct file *))
{
	int v = 0, n = 0;

	for (size_t i = 0; i < z->count; i++) {
		if (of && !of(&z->file[i]))
			continue;
		v = v << 1 | is(&z->file[i]);
		if (++n == 8) {
			put(b, v);
			v = n = 0;
		}
	}
	if (n)
		put(b, v << (8 - n));
}

static bool
is_empty(const struct file *f)
{
	return !f->size;
}

static bool
is_empty_file(const struct file *f)
{
	return !f->size && !f->folder;
}

/* One property of all files, with its size before it */
static void
property(struct bytes *b, int kind, struct bytes *what)
{
	number(b, (uint64_t)kind);
	number(b, what->n);
	bytes_add(b, what->p, what->n);
	what->n = 0;
}

static void
streams(struct bytes *b, const struct seven *z, uint64_t at, uint64_t packed,
    uint64_t size)
{
	static const struct { const char *kind, *id; size_t n; } ids[] = {
		{ "store", "\0", 1 }, { "deflate", "\4\1\10", 3 },
		{ "bzip2", "\4\2\2", 3 }, { "lzma1", "\3\1\1", 3 },
		{ "lzma2", "\x21", 1 }
	};

	put(b, 6);
	number(b, at);
	number(b, 1);
	put(b, 9);
	number(b, packed);
	put(b, 0);
	put(b, 7);
	put(b, 11);
	number(b, 1);
	put(b, 0);
	number(b, 1);
	for (size_t i = 0; i < KNOWN(ids); i++)
		if (!strcmp(z->kind, ids[i].kind)) {
			put(b, (int)ids[i].n | (z->head_size ? 0x20 : 0));
			bytes_add(b, ids[i].id, ids[i].n);
		}
	if (z->head_size) {
		number(b, z->head_size);
		bytes_add(b, z->head, z->head_size);
	}
	put(b, 12);
	number(b, size);
}

static void
name_add(struct bytes *b, const char *s)
{
	iconv_t c = iconv_open("UTF-16LE", "UTF-8");
	char *in = (char *)(uintptr_t)s;
	size_t n = strlen(s);

	if (c == (iconv_t)-1)
		die("there's no UTF-16 here");
	while (n) {
		char buf[512], *to = buf;
		size_t left = sizeof(buf);

		if (iconv(c, &in, &n, &to, &left) == (size_t)-1 && left ==
		    sizeof(buf)) {
			put_le(b, (uint8_t)*in++, 2);	/* It isn't UTF-8. */
			n--;
			continue;
		}
		bytes_add(b, buf, sizeof(buf) - left);
	}
	(void)iconv_close(c);
	put_le(b, 0, 2);
}

static void
seven_close(struct writer *w)
{
	struct seven *z = w->state;
	struct bytes b = { 0 }, p = { 0 };
	uint8_t head[32] = "7z\xbc\xaf\x27\x1c\0\4";
	size_t full = 0;
	struct in *in;

	z->size = z->pack->n;
	out_finish(z->pack);
	z->packed = (uint64_t)lseek(z->fd, 0, SEEK_CUR);
	for (size_t i = 0; i < z->count; i++)
		full += z->file[i].size > 0;

	put(&b, 1);
	if (full) {
		put(&b, 4);
		streams(&b, z, 0, z->packed, z->size);
		put(&b, 0);
		put(&b, 8);
		put(&b, 13);
		number(&b, full);
		if (full > 1)
			put(&b, 9);
		for (size_t i = 0, k = 0; i < z->count; i++)
			if (z->file[i].size && ++k < full)
				number(&b, z->file[i].size);
		put(&b, 10);
		put(&b, 1);
		for (size_t i = 0; i < z->count; i++)
			if (z->file[i].size)
				put_le(&b, z->file[i].crc, 4);
		put(&b, 0);
		put(&b, 0);
	}
	put(&b, 5);
	number(&b, z->count);
	if (full < z->count) {
		flags(&p, z, is_empty, NULL);
		property(&b, 14, &p);
		flags(&p, z, is_empty_file, is_empty);
		property(&b, 15, &p);
	}
	put(&p, 0);
	for (size_t i = 0; i < z->count; i++)
		name_add(&p, z->file[i].path);
	property(&b, 17, &p);
	for (int k = 0; k < 3; k++) {
		bool all = z->count > 0;

		for (size_t i = 0; i < z->count; i++)
			all &= z->file[i].time[k].set;
		if (!all)
			continue;
		put(&p, 1);
		put(&p, 0);
		for (size_t i = 0; i < z->count; i++) {
			const struct stamp *t = &z->file[i].time[k];

			put_le(&p, (uint64_t)(t->s + INT64_C(11644473600)) * 10000000 +
			    (uint64_t)t->ns / 100, 8);
		}
		property(&b, 18 + k, &p);
	}
	put(&p, 1);
	put(&p, 0);
	for (size_t i = 0; i < z->count; i++)
		put_le(&p, z->file[i].how, 4);
	property(&b, 21, &p);
	put(&b, 0);
	put(&b, 0);

	/* All this is packed as well, if that helps. */
	if (b.n > 256) {
		struct bytes small = { 0 };
		struct out *o;

		z->kind = "lzma2";
		o = pack_start(z, out_bytes(&small));
		out_write(o, b.p, b.n);
		out_finish(o);
		if (small.n + 32 < b.n) {
			size_t at = (size_t)z->packed;
			uint32_t crc = crc32_add(0, b.p, b.n);
			size_t size = b.n;

			if (write(z->fd, small.p, small.n) != (ssize_t)small.n)
				die("can't keep it for a moment");
			z->packed += small.n;
			b.n = 0;
			put(&b, 23);
			streams(&b, z, at, small.n, size);
			put(&b, 10);
			put(&b, 1);
			put_le(&b, crc, 4);
			put(&b, 0);
			put(&b, 0);
		}
		free(small.p);
	}
	to_le(head + 12, z->packed, 8);
	to_le(head + 20, b.n, 8);
	to_le(head + 28, crc32_add(0, b.p, b.n), 4);
	to_le(head + 8, crc32_add(0, head + 12, 20), 4);
	out_write(w->out, head, 32);
	(void)lseek(z->fd, 0, SEEK_SET);
	in = in_file(z->fd, "a file for a moment");
	while (in_next(in)) {
		out_write(w->out, in->p, in->n);
		in_pass(in, in->n);
	}
	if (in->error)
		die("%s", in->error);
	in_close(in);
	out_write(w->out, b.p, b.n);
	for (size_t i = 0; i < z->count; i++)
		free(z->file[i].path);
	free(z->file);
	free(b.p);
	free(p.p);
}

void
seven_make(struct writer *w)
{
	struct seven *z = w->state = get(sizeof(*z));
	int fd = z->fd = file_for_now();
	struct out *to;

	z->kind = set.store ? "store" : set.pack ? set.pack : "lzma2";
	to = out_file(dup(fd), "a file for a moment", 0, false);
	/* Something that counts, also if nothing is packed */
	z->pack = pack_start(z, out_new(to, count_write, NULL, 0));
	w->entry = seven_entry;
	w->data = seven_data;
	w->end = seven_end;
	w->close = seven_close;
}
