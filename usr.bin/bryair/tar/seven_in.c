/* SPDX-License-Identifier: 0BSD */
/* Reading 7z files. Their description is at the end, and mostly packed itself. */
#include <stdlib.h>

#include <lzma.h>

#include "archive.h"

enum {
	END, HEADER, PROPERTIES, MORE_STREAMS, STREAMS, FILES, PACKS, FOLDERS, PARTS,
	SIZE, CRC, FOLDER, UNPACKED, PART_COUNT, EMPTY, EMPTY_FILE, ANTI, NAMES,
	CTIME, ATIME, MTIME, HOW, COMMENT, PACKED_HEADER
};

enum { CODERS = 8, STREAMS_MOST = 16, NONE = -1 };

struct coder {
	uint64_t id;
	uint8_t head[8];		/* What it needs to know */
	size_t head_size;
	int in, ins;			/* The first of its inputs, and how many */
};

struct folder {				/* Packed as one, mostly of many files */
	struct coder coder[CODERS];
	int coders, ins;
	int from[STREAMS_MOST];		/* Which coder an input comes from, or NONE */
	int pack[STREAMS_MOST];		/* or which packed stream of this folder */
	int packs, main;
	uint64_t size[CODERS];
	size_t first_pack;
	uint64_t files;
};

struct file {
	char *name;
	uint64_t size;
	uint32_t crc, how;
	bool has_crc, empty, folder, anti;
	struct stamp time[3];		/* ctime, atime, mtime */
	size_t in;			/* Which folder it's in */
};

struct streams {
	uint64_t *at, *size;		/* of what's packed */
	size_t packs;
	struct folder *folder;
	size_t folders;
	uint64_t *part;			/* Sizes of files */
	uint32_t *crc;
	bool *has_crc;
	size_t parts;
};

struct seven {
	struct streams s;
	struct file *file;
	size_t count, next;
	struct file *now;
	uint64_t left, done;
	uint32_t crc;
	struct in *data;
	size_t open;			/* The folder that data is */
	uint64_t used;			/* of it */
};

/* ---- The description ---- */

struct cursor {
	const uint8_t *p, *end;
	bool bad;
};

static int
byte(struct cursor *c)
{
	if (c->p == c->end) {
		c->bad = true;
		return 0;
	}
	return *c->p++;
}

/* The ones at the start of the first byte say how many more there are. */
static uint64_t
number(struct cursor *c)
{
	int first = byte(c);
	uint64_t v = 0;

	for (int i = 0, bit = 0x80; i < 8; i++, bit >>= 1) {
		if (!(first & bit))
			return v | (uint64_t)(first & (bit - 1)) << (8 * i);
		v |= (uint64_t)byte(c) << (8 * i);
	}
	return v;
}

/* How many of something: each takes at least a bit of what's left, or it's damaged. */
static size_t
how_many(struct cursor *c)
{
	uint64_t n = number(c);

	if (n > (uint64_t)(c->end - c->p) * 8 + 8) {
		c->bad = true;
		return 0;
	}
	return (size_t)n;
}

static uint64_t
fixed(struct cursor *c, int n)
{
	uint64_t v = 0;

	for (int i = 0; i < n; i++)
		v |= (uint64_t)byte(c) << (8 * i);
	return v;
}

static void
flags(struct cursor *c, bool *to, size_t n, bool can_be_all)
{
	int v = 0;

	if (can_be_all && byte(c)) {
		for (size_t i = 0; i < n; i++)
			to[i] = true;
		return;
	}
	for (size_t i = 0; i < n; i++) {
		if (i % 8 == 0)
			v = byte(c);
		to[i] = v >> (7 - i % 8) & 1;
	}
}

static void
sums(struct cursor *c, uint32_t *crc, bool *has, size_t n)
{
	flags(c, has, n, true);
	for (size_t i = 0; i < n && !c->bad; i++)
		if (has[i])
			crc[i] = (uint32_t)fixed(c, 4);
}

static void
folder_read(struct cursor *c, struct folder *f)
{
	uint64_t n = number(c);
	bool packed[STREAMS_MOST], used[CODERS] = { false };
	int binds;

	if (!n || n > CODERS) {
		c->bad = true;
		return;
	}
	f->coders = (int)n;
	for (int i = 0; i < f->coders; i++) {
		struct coder *k = &f->coder[i];
		int how = byte(c);

		for (int j = 0; j < (how & 15); j++)
			k->id = k->id << 8 | (uint64_t)byte(c);
		k->in = f->ins;
		k->ins = 1;
		if (how & 0x10) {
			uint64_t ins = number(c);

			if (ins > 4 || number(c) != 1)
				c->bad = true;
			else
				k->ins = (int)ins;
		}
		if (how & 0x20) {
			uint64_t size = number(c);

			/* Long ones are only for what isn't known here. */
			for (uint64_t j = 0; j < size && !c->bad; j++) {
				int b = byte(c);

				if (j < sizeof(k->head))
					k->head[j] = (uint8_t)b;
			}
			k->head_size = (size_t)size;
		}
		f->ins += k->ins;
		if (c->bad || f->ins > STREAMS_MOST) {
			c->bad = true;
			return;
		}
	}
	for (int i = 0; i < f->ins; i++) {
		f->from[i] = NONE;
		packed[i] = true;
	}
	binds = f->coders - 1;
	for (int i = 0; i < binds; i++) {
		uint64_t in = number(c), out = number(c);

		if (in >= (uint64_t)f->ins || out >= (uint64_t)f->coders ||
		    !packed[in] || used[out]) {
			c->bad = true;
			return;
		}
		f->from[in] = (int)out;
		packed[in] = false;
		used[out] = true;
	}
	for (int i = 0; i < f->coders; i++)
		if (!used[i])
			f->main = i;
	f->packs = f->ins - binds;
	if (f->packs < 1)
		c->bad = true;
	else if (f->packs == 1) {
		for (int i = 0; i < f->ins; i++)
			if (packed[i])
				f->pack[i] = 0;
	} else
		for (int i = 0; i < f->packs; i++) {
			uint64_t in = number(c);

			if (in >= (uint64_t)f->ins || !packed[in]) {
				c->bad = true;
				return;
			}
			f->pack[in] = i;
			packed[in] = false;
		}
}

static void
streams_read(struct cursor *c, struct streams *s)
{
	uint64_t at = 32, sum;
	uint32_t *crc = NULL;
	bool *has = NULL;
	uint64_t kind = number(c);
	size_t n = 0, k = 0;

	if (kind == PACKS) {
		at += number(c);
		s->packs = how_many(c);
		s->at = get(s->packs * sizeof(*s->at));
		s->size = get(s->packs * sizeof(*s->size));
		while (!c->bad && (kind = number(c)) != END)
			if (kind == SIZE)
				for (size_t i = 0; i < s->packs; i++) {
					s->at[i] = at;
					s->size[i] = number(c);
					at += s->size[i];
				}
			else if (kind == CRC) {
				uint32_t *x = get(s->packs * sizeof(*x));
				bool *y = get(s->packs);

				sums(c, x, y, s->packs);
				free(x);
				free(y);
			} else
				c->bad = true;
		kind = number(c);
	}
	if (kind == FOLDERS && !c->bad) {
		size_t pack = 0;

		if (number(c) != FOLDER)
			c->bad = true;
		s->folders = how_many(c);
		if (byte(c))
			c->bad = true;
		s->folder = get(s->folders * sizeof(*s->folder));
		for (size_t i = 0; i < s->folders && !c->bad; i++) {
			folder_read(c, &s->folder[i]);
			s->folder[i].first_pack = pack;
			s->folder[i].files = 1;
			pack += (size_t)s->folder[i].packs;
		}
		if (pack > s->packs)
			c->bad = true;
		if (number(c) != UNPACKED)
			c->bad = true;
		for (size_t i = 0; i < s->folders && !c->bad; i++)
			for (int j = 0; j < s->folder[i].coders; j++)
				s->folder[i].size[j] = number(c);
		crc = get(s->folders * sizeof(*crc));
		has = get(s->folders);
		while (!c->bad && (kind = number(c)) != END)
			if (kind == CRC)
				sums(c, crc, has, s->folders);
			else
				c->bad = true;
		kind = number(c);
	}
	if (kind == PARTS && !c->bad) {
		kind = number(c);
		if (kind == PART_COUNT) {
			for (size_t i = 0; i < s->folders; i++)
				s->folder[i].files = how_many(c);
			kind = number(c);
		}
	} else if (kind == END)
		kind = PARTS;		/* One file in each, then */
	for (size_t i = 0; i < s->folders && !c->bad; i++)
		s->parts += s->folder[i].files;
	if (c->bad || s->parts > 1 << 26) {
		c->bad = true;
		goto out;
	}
	s->part = get(s->parts * sizeof(*s->part));
	s->crc = get(s->parts * sizeof(*s->crc));
	s->has_crc = get(s->parts);
	for (size_t i = 0; i < s->folders; i++) {
		struct folder *f = &s->folder[i];

		if (!f->files)
			continue;
		sum = 0;
		if (f->files > 1 && kind != SIZE)
			c->bad = true;
		for (uint64_t j = 0; j + 1 < f->files && !c->bad; j++)
			sum += s->part[n++] = number(c);
		if (c->bad || sum > f->size[f->main]) {
			c->bad = true;
			goto out;
		}
		s->part[n++] = f->size[f->main] - sum;
	}
	if (kind == SIZE)
		kind = number(c);
	/* Only what isn't known yet is said here. */
	for (size_t i = n = 0; i < s->folders; n += s->folder[i++].files)
		if (s->folder[i].files == 1 && has[i]) {
			s->has_crc[n] = true;
			s->crc[n] = crc[i];
		} else
			k += s->folder[i].files;
	if (kind == CRC) {
		uint32_t *new = get(k * sizeof(*new));
		bool *is = get(k);

		sums(c, new, is, k);
		for (size_t i = n = k = 0; i < s->folders; i++)
			for (uint64_t j = 0; j < s->folder[i].files; j++, n++)
				if (!s->has_crc[n]) {
					s->has_crc[n] = is[k];
					s->crc[n] = new[k++];
				}
		free(new);
		free(is);
		kind = number(c);
	}
	if (kind != PARTS) {
		if (kind != END || number(c) != END)
			c->bad = true;
	}
out:
	free(crc);
	free(has);
}

static void
streams_free(struct streams *s)
{
	free(s->at);
	free(s->size);
	free(s->folder);
	free(s->part);
	free(s->crc);
	free(s->has_crc);
	memset(s, 0, sizeof(*s));
}

static char *
name_read(struct cursor *c)
{
	size_t n = 0, room = 0;
	char *s = NULL;

	for (;;) {
		uint32_t v = (uint32_t)fixed(c, 2);

		if (v >= 0xd800 && v < 0xdc00)	/* One of two halves */
			v = 0x10000 + ((v - 0xd800) << 10) +
			    (((uint32_t)fixed(c, 2) - 0xdc00) & 0x3ff);
		if (n + 5 > room)
			s = get_more(s, room += 64);
		if (c->bad || !v) {
			s[n] = '\0';
			return s;
		}
		if (v < 0x80)
			s[n++] = (char)v;
		else if (v < 0x800) {
			s[n++] = (char)(0xc0 | v >> 6);
			s[n++] = (char)(0x80 | (v & 63));
		} else if (v < 0x10000) {
			s[n++] = (char)(0xe0 | v >> 12);
			s[n++] = (char)(0x80 | (v >> 6 & 63));
			s[n++] = (char)(0x80 | (v & 63));
		} else {
			s[n++] = (char)(0xf0 | v >> 18);
			s[n++] = (char)(0x80 | (v >> 12 & 63));
			s[n++] = (char)(0x80 | (v >> 6 & 63));
			s[n++] = (char)(0x80 | (v & 63));
		}
	}
}

static void
files_read(struct cursor *c, struct seven *z)
{
	size_t n = z->count = how_many(c), part = 0, folder = 0, empties = 0;
	uint64_t of = 0;
	bool *is = get(n);

	z->file = get(n * sizeof(*z->file));
	while (!c->bad) {
		uint64_t kind = number(c), size;
		struct cursor in;

		if (kind == END)
			break;
		size = number(c);
		if (size > (uint64_t)(c->end - c->p)) {
			c->bad = true;
			break;
		}
		in = (struct cursor){ c->p, c->p + size, false };
		c->p += size;
		switch (kind) {
		case EMPTY:
			flags(&in, is, n, false);
			for (size_t i = empties = 0; i < n; i++) {
				z->file[i].empty = z->file[i].folder = is[i];
				empties += is[i];
			}
			break;
		case EMPTY_FILE: case ANTI:
			flags(&in, is, empties, false);
			for (size_t i = 0, k = 0; i < n; i++)
				if (z->file[i].empty && is[k++]) {
					if (kind == ANTI)
						z->file[i].anti = true;
					else
						z->file[i].folder = false;
				}
			break;
		case NAMES:
			if (byte(&in))
				in.bad = true;
			for (size_t i = 0; i < n && !in.bad; i++) {
				free(z->file[i].name);
				z->file[i].name = name_read(&in);
			}
			break;
		case CTIME: case ATIME: case MTIME: case HOW:
			flags(&in, is, n, true);
			if (byte(&in))
				in.bad = true;
			for (size_t i = 0; i < n && !in.bad; i++) {
				uint64_t v;

				if (!is[i])
					continue;
				v = fixed(&in, kind == HOW ? 4 : 8);
				if (kind == HOW)
					z->file[i].how = (uint32_t)v;
				else
					z->file[i].time[kind - CTIME] = (struct stamp){
					    (int64_t)(v / 10000000) -
					    INT64_C(11644473600),
					    (int32_t)(v % 10000000) * 100, true };
			}
			break;
		}
		if (in.bad)
			c->bad = true;
	}
	free(is);
	for (size_t i = 0; i < n && !c->bad; i++) {
		struct file *f = &z->file[i];

		if (f->empty)
			continue;
		while (folder < z->s.folders && of == z->s.folder[folder].files) {
			folder++;
			of = 0;
		}
		if (folder == z->s.folders || part >= z->s.parts) {
			c->bad = true;
			break;
		}
		f->in = folder;
		f->size = z->s.part[part];
		f->crc = z->s.crc[part];
		f->has_crc = z->s.has_crc[part++];
		of++;
	}
}

/* ---- Unpacking ---- */

/* x86 programs, where the goals of jumps are in streams of their own: BCJ2 */
struct jumps {
	struct in *in[4];		/* The rest, calls, jumps, and which are there */
	uint32_t range, code;
	uint16_t odds[256 + 2];
	uint8_t last;
	bool open;
	uint64_t at, size;
	size_t n;
	uint8_t out[1 << 16];
};

static bool
jumps_bit(struct jumps *j, uint16_t *odds, bool *bit)
{
	uint32_t part = (j->range >> 11) * *odds;
	int b;

	*bit = j->code >= part;
	if (*bit) {
		j->range -= part;
		j->code -= part;
		*odds = (uint16_t)(*odds - (*odds >> 5));
	} else {
		j->range = part;
		*odds = (uint16_t)(*odds + ((2048 - *odds) >> 5));
	}
	if (j->range < 1 << 24) {
		if ((b = in_byte(j->in[3])) < 0)
			return false;
		j->range <<= 8;
		j->code = j->code << 8 | (uint32_t)b;
	}
	return true;
}

static bool
jumps_more(struct in *in)
{
	struct jumps *j = in->state;
	size_t n = 0;

	if (!j->open) {
		uint8_t start[5];

		if (in_read(j->in[3], start, 5) != 5)
			goto bad;
		j->code = be32_at(start + 1);
		j->range = UINT32_MAX;
		for (size_t i = 0; i < KNOWN(j->odds); i++)
			j->odds[i] = 1024;
		j->open = true;
	}
	while (n < sizeof(j->out) - 4 && j->at < j->size) {
		int b = in_byte(j->in[0]);
		bool jump, is;
		uint8_t to[4];
		uint32_t v;

		if (b < 0)
			goto bad;
		j->out[n++] = (uint8_t)b;
		j->at++;
		jump = (b & 0xfe) == 0xe8 || (j->last == 0x0f && (b & 0xf0) == 0x80);
		if (!jump || j->at == j->size) {
			j->last = (uint8_t)b;
			continue;
		}
		if (!jumps_bit(j, &j->odds[b == 0xe8 ? j->last : b == 0xe9 ? 256 : 257],
		    &is))
			goto bad;
		j->last = (uint8_t)b;
		if (!is)
			continue;
		if (in_read(j->in[b == 0xe8 ? 1 : 2], to, 4) != 4)
			goto bad;
		v = be32_at(to) - (uint32_t)(j->at + 4);
		to_le(to, v, 4);
		for (int i = 0; i < 4 && j->at < j->size; i++, j->at++)
			j->out[n++] = to[i];
		j->last = to[3];
	}
	in->p = j->out;
	in->n = n;
	return n > 0;
bad:
	in->error = "it's damaged";
	return false;
}

static void
jumps_close(struct in *in)
{
	struct jumps *j = in->state;

	for (int i = 0; i < 4; i++)
		in_close(j->in[i]);
}

/* liblzma changes programs back only together with what it unpacks: so this makes it look
 * as if it were packed with LZMA2, in parts that are as they were. */
struct parts {
	bool any;
	uint8_t buf[3 + (1 << 16)];
};

static bool
parts_more(struct in *in)
{
	struct parts *z = in->state;
	size_t n = in_read(in->from, z->buf + 3, 1 << 16);

	if (!n && !in->from->error && !z->any) {
		z->any = true;
		z->buf[0] = 0;
		in->p = z->buf;
		in->n = 1;
		return true;
	}
	if (!n)
		return false;
	z->buf[0] = in_place(in) ? 2 : 1;
	z->buf[1] = (uint8_t)((n - 1) >> 8);
	z->buf[2] = (uint8_t)(n - 1);
	in->p = z->buf;
	in->n = n + 3;
	return true;
}

static struct in *coder_open(struct reader *r, const struct streams *s,
    const struct folder *f, int which, int deep);

static struct in *
input_open(struct reader *r, const struct streams *s, const struct folder *f, int in,
    int deep)
{
	size_t pack;

	if (f->from[in] != NONE)
		return coder_open(r, s, f, f->from[in], deep + 1);
	pack = f->first_pack + (size_t)f->pack[in];
	return in_part(r->in, s->at[pack], s->size[pack]);
}

/* Returns NULL with an error if it can't be done. */
static struct in *
coder_open(struct reader *r, const struct streams *s, const struct folder *f, int which,
    int deep)
{
	static const struct { uint64_t id; lzma_vli filter; } simple[] = {
		{ 0x03, LZMA_FILTER_DELTA }, { 0x04, LZMA_FILTER_X86 },
		{ 0x05, LZMA_FILTER_POWERPC }, { 0x06, LZMA_FILTER_IA64 },
		{ 0x07, LZMA_FILTER_ARM }, { 0x08, LZMA_FILTER_ARMTHUMB },
		{ 0x09, LZMA_FILTER_SPARC },
#ifdef LZMA_FILTER_ARM64
		{ 0x0a, LZMA_FILTER_ARM64 },
#endif
#ifdef LZMA_FILTER_RISCV
		{ 0x0b, LZMA_FILTER_RISCV },
#endif
		{ 0x03030103, LZMA_FILTER_X86 }, { 0x03030205, LZMA_FILTER_POWERPC },
		{ 0x03030401, LZMA_FILTER_IA64 }, { 0x03030501, LZMA_FILTER_ARM },
		{ 0x03030701, LZMA_FILTER_ARMTHUMB }, { 0x03030805, LZMA_FILTER_SPARC }
	};
	const struct coder *c = &f->coder[which];
	lzma_filter filters[3];
	lzma_options_delta delta;
	lzma_options_lzma plain;
	struct in *in, *from;
	int n = 0;

	if (deep > CODERS)
		goto damaged;
	if (c->id == 0x0303011b && c->ins == 4) {
		struct jumps *j;

		in = in_new(NULL, NULL, jumps_more, jumps_close, sizeof(*j));
		j = in->state;
		j->size = f->size[which];
		for (int i = 0; i < 4; i++)
			if (!(j->in[i] = input_open(r, s, f, c->in + i, deep))) {
				in_close(in);
				return NULL;
			}
		return in;
	}
	for (size_t i = 0; i < KNOWN(simple); i++)
		if (c->id == simple[i].id && c->ins == 1) {
			filters[n].id = simple[i].filter;
			filters[n].options = NULL;
			if (simple[i].filter == LZMA_FILTER_DELTA) {
				delta = (lzma_options_delta){
				    .type = LZMA_DELTA_TYPE_BYTE,
				    .dist = c->head[0] + 1u };
				filters[n].options = &delta;
			}
			n++;
			if (f->from[c->in] != NONE && (f->coder[f->from[c->in]].id ==
			    0x21 || f->coder[f->from[c->in]].id == 0x030101)) {
				c = &f->coder[f->from[c->in]];
				break;
			}
			if (!(from = input_open(r, s, f, c->in, deep)))
				return NULL;
			(void)lzma_lzma_preset(&plain, 6);
			filters[n++] = (lzma_filter){ LZMA_FILTER_LZMA2, &plain };
			filters[n] = (lzma_filter){ LZMA_VLI_UNKNOWN, NULL };
			return in_lzma_raw(in_new(from, NULL, parts_more, NULL,
			    sizeof(struct parts)), filters, f->size[which]);
		}
	if (c->ins != 1)
		goto unknown;
	if (c->id == 0x21 || c->id == 0x030101) {
		lzma_filter *last = &filters[n++];
		lzma_options_lzma *o;

		last->id = c->id == 0x21 ? LZMA_FILTER_LZMA2 : LZMA_FILTER_LZMA1;
		last->options = NULL;
		if (c->head_size > sizeof(c->head) || lzma_properties_decode(last,
		    NULL, c->head, c->head_size) != LZMA_OK)
			goto damaged;
		o = last->options;
		if (c->id == 0x030101) {	/* It has to know where the end is. */
			last->id = LZMA_FILTER_LZMA1EXT;
			o->ext_flags = LZMA_LZMA1EXT_ALLOW_EOPM;
			lzma_set_ext_size(*o, f->size[which]);
		}
		filters[n] = (lzma_filter){ LZMA_VLI_UNKNOWN, NULL };
		if ((from = input_open(r, s, f, c->in, deep)))
			in = in_lzma_raw(from, filters, f->size[which]);
		else
			in = NULL;
		free(o);
		return in;
	}
	if (!(from = input_open(r, s, f, c->in, deep)))
		return NULL;
	switch (c->id) {
	case 0x00: return from;
	case 0x040108: return in_inflate(from, false);
	case 0x040109: return in_inflate(from, true);
	case 0x040202: return in_bzip2(from);
	case 0x04f71101: return in_zstd(from);
	case 0x04f71104: return in_lz4(from);
	}
	in_close(from);
unknown:
	r->error = c->id == 0x06f10701 ? "it has a password: install 7-zip for that" :
	    c->id == 0x030401 ? "it's packed with PPMd, which isn't known here: "
	    "install 7-zip" : "it's packed in a way that isn't known here: install 7-zip";
	return NULL;
damaged:
	r->error = "it's damaged";
	return NULL;
}

/* ---- Files ---- */

static int
seven_next(struct reader *r, struct entry *e)
{
	struct seven *z = r->state;
	struct file *f;

	do {
		if (z->next == z->count)
			return 0;
		f = z->now = &z->file[z->next++];
	} while (f->anti);		/* It says that a file is to go. */
	e->path = copy(f->name ? f->name : "data");
	e->uid = e->gid = -1;
	e->has_size = true;
	e->size = f->size;
	e->ctime = (struct stamp){ 0, 0, false };
	e->btime = f->time[0];
	e->atime = f->time[1];
	e->mtime = f->time[2];
	if (f->how & 0x8000)
		e->mode = (mode_t)(f->how >> 16);
	if (!(e->mode & S_IFMT))
		e->mode = f->folder || f->how & 16 ? S_IFDIR | 0777 : S_IFREG | 0666;
	if (f->how & 1)
		e->mode &= ~0222u;
	z->left = f->size;
	z->done = 0;
	z->crc = 0;
	if (S_ISLNK(e->mode)) {
		const uint8_t *p;
		uint64_t at;
		ssize_t n;
		size_t have = 0;

		if (e->size > 1 << 20) {
			r->error = "it's damaged";
			return -1;
		}
		e->link = get((size_t)e->size + 1);
		while ((n = r->data(r, &p, &at)) > 0) {
			memcpy(e->link + have, p, (size_t)n);
			have += (size_t)n;
		}
		if (n < 0)
			return -1;
		e->size = 0;
	} else if (!S_ISREG(e->mode))
		e->size = 0;
	return 1;
}

static ssize_t
seven_data(struct reader *r, const uint8_t **p, uint64_t *at)
{
	struct seven *z = r->state;
	struct file *f = z->now;
	size_t n;

	if (!z->left) {
		if (f->has_crc && f->size && z->crc != f->crc) {
			f->has_crc = false;
			r->error = "it's damaged: the checksum doesn't fit";
			return -1;
		}
		return 0;
	}
	if (!z->done) {			/* Find it in its folder. */
		uint64_t start = 0;

		for (struct file *k = f; k-- > z->file;)
			if (!k->empty) {
				if (k->in != f->in)
					break;
				start += k->size;
			}
		if (!z->data || z->open != f->in || z->used > start) {
			const struct folder *o = &z->s.folder[f->in];

			if (z->data)
				in_close(z->data);
			z->open = f->in;
			z->used = 0;
			if (!(z->data = coder_open(r, &z->s, o, o->main, 0))) {
				z->left = 0;
				f->has_crc = false;
				return -1;
			}
		}
		start -= z->used;
		if (in_skip(z->data, start) != start)
			goto cut;
		z->used += start;
	}
	if (!z->data->n && !in_next(z->data))
		goto cut;
	n = z->data->n < z->left ? z->data->n : (size_t)z->left;
	*p = z->data->p;
	*at = z->done;
	in_pass(z->data, n);
	z->done += n;
	z->used += n;
	z->left -= n;
	z->crc = crc32_add(z->crc, *p, n);
	return (ssize_t)n;
cut:
	r->error = z->data->error ? z->data->error : "the end is missing";
	z->left = 0;
	f->has_crc = false;
	return -1;
}

static void
seven_close(struct reader *r)
{
	struct seven *z = r->state;

	if (z->data)
		in_close(z->data);
	streams_free(&z->s);
	for (size_t i = 0; i < z->count; i++)
		free(z->file[i].name);
	free(z->file);
	free(z);
}

bool
seven_open(struct reader *r)
{
	struct in *in = r->in;
	struct seven *z;
	uint8_t head[32], *all = NULL;
	uint64_t at, size;

	if (in->n < 32 || memcmp(in->p, "7z\xbc\xaf\x27\x1c", 6))
		return false;
	r->in = in = in_seekable(in);
	z = r->state = get(sizeof(*z));
	r->format = "7-Zip";
	r->next = seven_next;
	r->data = seven_data;
	r->close = seven_close;
	if (in_read(in, head, 32) != 32 || crc32_add(0, head + 12, 20) !=
	    le32(head + 8))
		goto bad;
	at = le64(head + 12);
	size = le64(head + 20);
	if (!size)
		return true;
	if (size > 1 << 30 || at > INT64_MAX - 32 || !in_seek(in, at + 32))
		goto bad;
	all = get((size_t)size);
	if (in_read(in, all, (size_t)size) != size || crc32_add(0, all,
	    (size_t)size) != le32(head + 28))
		goto bad;
	for (int deep = 0;; deep++) {
		struct cursor c = { all, all + size, false };
		uint64_t kind = number(&c);

		if (kind == HEADER) {
			kind = number(&c);
			if (kind == PROPERTIES) {
				while (!c.bad && number(&c) != END) {
					uint64_t n = number(&c);

					while (n-- && !c.bad)
						(void)byte(&c);
				}
				kind = number(&c);
			}
			if (kind == MORE_STREAMS) {
				struct streams s = { 0 };

				streams_read(&c, &s);
				streams_free(&s);
				kind = number(&c);
			}
			if (kind == STREAMS) {
				streams_read(&c, &z->s);
				kind = number(&c);
			}
			if (kind == FILES && !c.bad)
				files_read(&c, z);
			if (c.bad)
				goto bad;
			free(all);
			return true;
		}
		if (kind == PACKED_HEADER && deep < 4) {
			struct streams s = { 0 };
			struct in *from;
			uint8_t *new = NULL;
			size_t n = 0;

			streams_read(&c, &s);
			if (c.bad || s.folders != 1 || (n = (size_t)s.folder[0].size[
			    s.folder[0].main]) > 1 << 30 || !n) {
				streams_free(&s);
				goto bad;
			}
			if ((from = coder_open(r, &s, &s.folder[0], s.folder[0].main,
			    0))) {
				new = get(n);
				if (in_read(from, new, n) != n || (s.has_crc[0] &&
				    crc32_add(0, new, n) != s.crc[0]))
					r->error = "it's damaged";
				in_close(from);
			}
			streams_free(&s);
			free(all);
			all = new;
			size = n;
			if (r->error)
				goto bad;
			continue;
		}
		goto bad;
	}
bad:
	free(all);
	if (!r->error)
		r->error = in->error ? in->error : "it's damaged";
	return true;
}
