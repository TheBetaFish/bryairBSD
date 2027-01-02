/* SPDX-License-Identifier: 0BSD */
/* Steps that libbz2 and liblzma do, and text. And finding out what something is. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

#include <bzlib.h>
#include <lzma.h>

#include "flow.h"

enum { ROOM = 1 << 17 };

/* ---- bzip2 ---- */

struct bunzip {
	bz_stream s;
	bool open, any;
	char out[ROOM];
};

static bool
bunzip_more(struct in *in)
{
	struct bunzip *z = in->state;
	struct in *from = in->from;

	z->s.next_out = z->out;
	z->s.avail_out = ROOM;
	while (z->s.avail_out == ROOM) {
		unsigned n;
		int e;

		if (!z->open) {
			/* It can be several files. */
			if (!in_look(from, 4) || memcmp(from->p, "BZh", 3)) {
				if (!z->any)
					goto bad;
				break;
			}
			if (BZ2_bzDecompressInit(&z->s, 0, 0) != BZ_OK)
				die("there isn't enough memory");
			z->open = z->any = true;
		}
		if (!from->n)
			(void)in_next(from);
		z->s.next_in = (char *)(uintptr_t)from->p;
		n = z->s.avail_in = from->n < 1 << 30 ? (unsigned)from->n : 1 << 30;
		e = BZ2_bzDecompress(&z->s);
		in_pass(from, n - z->s.avail_in);
		if (e == BZ_STREAM_END) {
			(void)BZ2_bzDecompressEnd(&z->s);
			z->open = false;
		} else if (e != BZ_OK || (!n && z->s.avail_out == ROOM))
			goto bad;
	}
	in->p = (uint8_t *)z->out;
	in->n = ROOM - z->s.avail_out;
	return in->n > 0;
bad:
	in->error = from->error ? from->error : from->n || from->more ?
	    "the bzip2 data is damaged" : "the end is missing";
	return false;
}

static void
bunzip_close(struct in *in)
{
	struct bunzip *z = in->state;

	if (z->open)
		(void)BZ2_bzDecompressEnd(&z->s);
}

struct in *
in_bzip2(struct in *from)
{
	return in_new(from, "bzip2", bunzip_more, bunzip_close, sizeof(struct bunzip));
}

struct bzip {
	bz_stream s;
	char out[ROOM];
};

static void
bzip_go(struct out *out, int action)
{
	struct bzip *z = out->state;
	int e;

	do {
		z->s.next_out = z->out;
		z->s.avail_out = ROOM;
		if ((e = BZ2_bzCompress(&z->s, action)) < 0)
			die("bzip2: it failed (%d)", e);
		out_write(out->to, z->out, ROOM - z->s.avail_out);
	} while (action == BZ_RUN ? z->s.avail_in > 0 : e != BZ_STREAM_END);
}

static void
bzip_write(struct out *out, const uint8_t *p, size_t n)
{
	struct bzip *z = out->state;

	z->s.next_in = (char *)(uintptr_t)p;
	z->s.avail_in = (unsigned)n;
	bzip_go(out, BZ_RUN);
}

static void
bzip_finish(struct out *out)
{
	bzip_go(out, BZ_FINISH);
	(void)BZ2_bzCompressEnd(&((struct bzip *)out->state)->s);
}

struct out *
out_bzip2(struct out *to, int level)
{
	struct out *out = out_new(to, bzip_write, bzip_finish, sizeof(struct bzip));

	if (BZ2_bzCompressInit(&((struct bzip *)out->state)->s, level, 0, 0) != BZ_OK)
		die("there isn't enough memory");
	return out;
}

/* ---- xz, lzma and lzip ---- */

struct lzma {
	lzma_stream s;
	bool done;
	uint64_t left;			/* Of raw data, which doesn't say its end */
	uint8_t out[ROOM];
};

static bool
lzma_more(struct in *in)
{
	struct lzma *z = in->state;
	struct in *from = in->from;
	size_t room = z->left < ROOM ? (size_t)z->left : ROOM;

	if (z->done || !room)
		return false;
	z->s.next_out = z->out;
	z->s.avail_out = room;
	while (z->s.avail_out == room) {
		lzma_ret e;
		size_t n;

		if (!from->n)
			(void)in_next(from);
		z->s.next_in = from->p;
		n = z->s.avail_in = from->n;
		e = lzma_code(&z->s, n ? LZMA_RUN : LZMA_FINISH);
		in_pass(from, n - z->s.avail_in);
		if (e == LZMA_STREAM_END) {
			z->done = true;
			break;
		}
		if (e == LZMA_MEM_ERROR)
			die("there isn't enough memory");
		if (e != LZMA_OK) {
			in->error = from->error ? from->error : e == LZMA_BUF_ERROR ?
			    "the end is missing" : "the packed data is damaged";
			return false;
		}
	}
	in->p = z->out;
	in->n = room - z->s.avail_out;
	z->left -= in->n;
	return in->n > 0;
}

static void
lzma_close(struct in *in)
{
	lzma_end(&((struct lzma *)in->state)->s);
}

static struct in *
lzma_new(struct in *from, const char *name, struct lzma **z)
{
	struct in *in = in_new(from, name, lzma_more, lzma_close, sizeof(struct lzma));

	*z = in->state;
	(*z)->s = (lzma_stream)LZMA_STREAM_INIT;
	(*z)->left = UINT64_MAX;
	return in;
}

struct in *
in_lzma_any(struct in *from, const char *name)
{
	struct lzma *z;
	struct in *in = lzma_new(from, name, &z);

	if ((!strcmp(name, "lzip") ? lzma_lzip_decoder(&z->s, UINT64_MAX,
	    LZMA_CONCATENATED) : lzma_auto_decoder(&z->s, UINT64_MAX,
	    LZMA_CONCATENATED)) != LZMA_OK)
		die("there isn't enough memory");
	return in;
}

struct in *
in_lzma_raw(struct in *from, void *filters, uint64_t size)
{
	struct lzma *z;
	struct in *in = lzma_new(from, NULL, &z);

	z->left = size;
	if (lzma_raw_decoder(&z->s, filters) != LZMA_OK)
		in->error = "it's packed in a way that isn't known here";
	return in;
}

struct pack {
	lzma_stream s;
	bool lzip;
	uint32_t crc;
	uint64_t n;
	uint8_t out[ROOM];
};

static void
pack_go(struct out *out, lzma_action action)
{
	struct pack *z = out->state;
	lzma_ret e;

	do {
		z->s.next_out = z->out;
		z->s.avail_out = ROOM;
		e = lzma_code(&z->s, action);
		if (e != LZMA_OK && e != LZMA_STREAM_END)
			die("xz: it failed (%d)", (int)e);
		z->n += ROOM - z->s.avail_out;
		out_write(out->to, z->out, ROOM - z->s.avail_out);
	} while (action == LZMA_RUN ? z->s.avail_in > 0 : e != LZMA_STREAM_END);
}

static void
pack_write(struct out *out, const uint8_t *p, size_t n)
{
	struct pack *z = out->state;

	if (z->lzip)
		z->crc = crc32_add(z->crc, p, n);
	z->s.next_in = p;
	z->s.avail_in = n;
	pack_go(out, LZMA_RUN);
}

static void
pack_finish(struct out *out)
{
	struct pack *z = out->state;
	uint8_t end[20];

	pack_go(out, LZMA_FINISH);
	lzma_end(&z->s);
	if (z->lzip) {
		to_le(end, z->crc, 4);
		to_le(end + 4, out->n, 8);
		to_le(end + 12, z->n + 26, 8);
		out_write(out->to, end, 20);
	}
}

struct out *
out_lzma(struct out *to, const char *kind, int level, int threads)
{
	struct out *out = out_new(to, pack_write, pack_finish, sizeof(struct pack));
	struct pack *z = out->state;
	lzma_options_lzma lzma;
	lzma_ret e;

	z->s = (lzma_stream)LZMA_STREAM_INIT;
	(void)lzma_lzma_preset(&lzma, (uint32_t)level);
	if (!strcmp(kind, "lzma"))
		e = lzma_alone_encoder(&z->s, &lzma);
	else if (!strcmp(kind, "lzip")) {
		lzma_filter filters[2] = { { LZMA_FILTER_LZMA1, &lzma },
		    { LZMA_VLI_UNKNOWN, NULL } };
		uint8_t head[6] = { 'L', 'Z', 'I', 'P', 1, 12 };

		if (lzma.dict_size > 1 << 29)
			lzma.dict_size = 1 << 29;
		while (1u << head[5] < lzma.dict_size)
			head[5]++;
		z->lzip = true;
		e = lzma_raw_encoder(&z->s, filters);
		out_write(to, head, 6);
	} else if (threads != 1) {
		lzma_mt mt = { .threads = threads ? (uint32_t)threads :
		    lzma_cputhreads(), .preset = (uint32_t)level,
		    .check = LZMA_CHECK_CRC64 };

		if (!mt.threads)
			mt.threads = 1;
		e = lzma_stream_encoder_mt(&z->s, &mt);
	} else
		e = lzma_easy_encoder(&z->s, (uint32_t)level, LZMA_CHECK_CRC64);
	if (e != LZMA_OK)
		die("there isn't enough memory");
	return out;
}

struct out *
out_lzma_raw(struct out *to, void *filters)
{
	struct out *out = out_new(to, pack_write, pack_finish, sizeof(struct pack));
	struct pack *z = out->state;

	z->s = (lzma_stream)LZMA_STREAM_INIT;
	if (lzma_raw_encoder(&z->s, filters) != LZMA_OK)
		die("there isn't enough memory");
	return out;
}

/* ---- uuencode and base64 ---- */

static const char base64[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

struct lines {
	bool base64, end;
	size_t n;
	uint8_t part[57];
	uint8_t out[1 << 12];
};

static bool
lines_more(struct in *in)
{
	struct lines *z = in->state;
	struct in *from = in->from;
	size_t n = 0;

	while (!z->end && !n) {
		char line[1024];
		size_t len = 0;
		int c;

		while ((c = in_byte(from)) >= 0 && c != '\n')
			if (c != '\r' && len < sizeof(line) - 1)
				line[len++] = (char)c;
		line[len] = '\0';
		if (c < 0 && !len) {
			in->error = from->error ? from->error : "the end is missing";
			return false;
		}
		if (z->base64) {
			uint32_t v = 0;
			int have = 0;

			if (!strncmp(line, "====", 4)) {
				z->end = true;
				break;
			}
			for (size_t i = 0; i < len && line[i] != '='; i++) {
				const char *at = strchr(base64, line[i]);

				if (!at)
					continue;
				v = v << 6 | (uint32_t)(at - base64);
				if (++have % 4 == 0)
					for (int k = 16; k >= 0; k -= 8)
						z->out[n++] = (uint8_t)(v >> k);
			}
			if (have % 4 == 2)
				z->out[n++] = (uint8_t)(v >> 4);
			else if (have % 4 == 3) {
				z->out[n++] = (uint8_t)(v >> 10);
				z->out[n++] = (uint8_t)(v >> 2);
			}
		} else {
			size_t size = (size_t)((line[0] - ' ') & 63);

			if (!strcmp(line, "end")) {
				z->end = true;
				break;
			}
			memset(line + len, ' ', 90 < sizeof(line) - len ? 90 : 0);
			for (size_t i = 0; i < size; i += 3) {
				uint32_t v = 0;

				for (size_t k = 0; k < 4; k++)
					v = v << 6 | (uint32_t)((line[1 + i / 3 * 4 +
					    k] - ' ') & 63);
				for (int k = 16; k >= 0 && n < size; k -= 8)
					z->out[n++] = (uint8_t)(v >> k);
			}
		}
	}
	in->p = z->out;
	in->n = n;
	return n > 0;
}

static void
line_put(struct out *out)
{
	struct lines *z = out->state;
	char line[90];
	size_t n = 0;
	static const char zeros[3];

	memcpy(z->part + z->n, zeros, z->n + 3 <= sizeof(z->part) ? 3 : 0);
	if (!z->base64)
		line[n++] = z->n ? (char)(' ' + z->n) : '`';
	for (size_t i = 0; i < z->n; i += 3) {
		uint32_t v = (uint32_t)z->part[i] << 16 |
		    (uint32_t)z->part[i + 1] << 8 | z->part[i + 2];

		for (int k = 18; k >= 0; k -= 6) {
			int c = (int)(v >> k & 63);

			if (z->base64)
				line[n++] = i + (size_t)(18 - k) / 6 > z->n ? '=' :
				    base64[c];
			else
				line[n++] = c ? (char)(' ' + c) : '`';
		}
	}
	line[n++] = '\n';
	out_write(out->to, line, n);
	z->n = 0;
}

static void
lines_write(struct out *out, const uint8_t *p, size_t n)
{
	struct lines *z = out->state;
	size_t most = z->base64 ? 57 : 45;

	while (n) {
		size_t k = most - z->n < n ? most - z->n : n;

		memcpy(z->part + z->n, p, k);
		z->n += k;
		p += k;
		n -= k;
		if (z->n == most)
			line_put(out);
	}
}

static void
lines_finish(struct out *out)
{
	struct lines *z = out->state;

	if (z->n)
		line_put(out);
	if (z->base64)
		out_write(out->to, "====\n", 5);
	else
		out_write(out->to, "`\nend\n", 6);
}

struct out *
out_text(struct out *to, bool as_base64, const char *name)
{
	struct out *out = out_new(to, lines_write, lines_finish, sizeof(struct lines));
	char *head = text("begin%s 644 %s\n", as_base64 ? "-base64" : "", name);

	((struct lines *)out->state)->base64 = as_base64;
	out_write(to, head, strlen(head));
	free(head);
	return out;
}

/* ---- What is it? ---- */

/* "begin 644 name", or "begin-base64", perhaps after the head of a letter */
static struct in *
text_start(struct in *from)
{
	const char *p, *end, *line;
	bool is_base64;

	(void)in_look(from, 1024);
	p = (const char *)from->p;
	end = p + (from->n < 1 << 16 ? from->n : 1 << 16);
	for (line = p; line && line < end; line = memchr(line, '\n',
	    (size_t)(end - line)), line = line ? line + 1 : NULL) {
		size_t n = (size_t)(end - line), k;

		is_base64 = n > 13 && !memcmp(line, "begin-base64 ", 13);
		k = is_base64 ? 13 : 6;
		if (n > k + 5 && (is_base64 || !memcmp(line, "begin ", 6)) &&
		    isdigit((unsigned char)line[k]) &&
		    isdigit((unsigned char)line[k + 1]) &&
		    isdigit((unsigned char)line[k + 2])) {
			struct in *in;
			int c;

			in_pass(from, (size_t)(line - p));
			while ((c = in_byte(from)) >= 0 && c != '\n')
				;
			in = in_new(from, "uu", lines_more, NULL,
			    sizeof(struct lines));
			((struct lines *)in->state)->base64 = is_base64;
			return in;
		}
		for (size_t i = 0; i < n && i < 200 && line[i] != '\n'; i++)
			if (!isprint((unsigned char)line[i]) && !isspace(
			    (unsigned char)line[i]))
				return NULL;
	}
	return NULL;
}

/* An RPM package: a head, two lists of things about it, and a packed cpio archive */
static bool
rpm_start(struct in *from)
{
	in_pass(from, 96);
	for (int i = 0; i < 2; i++) {
		uint64_t n;

		if (!in_look(from, 16) || memcmp(from->p, "\x8e\xad\xe8\x01", 4))
			return false;
		n = 16 + 16 * (uint64_t)be32_at(from->p + 8) +
		    be32_at(from->p + 12);
		if (!i)
			n = (n + 7) / 8 * 8;
		if (in_skip(from, n) != n)
			return false;
	}
	return true;
}

static bool
looks_like_lzma(const uint8_t *p)
{
	uint32_t dict = le32(p + 1);
	uint64_t size = le64(p + 5);

	/* It has no mark of its own, so this goes by what's usual. */
	return p[0] < 225 && p[0] == 0x5d && dict >= 4096 &&
	    (dict & (dict - 1)) * (dict & (dict / 2 - 1)) == 0 && !p[13] &&
	    (size == UINT64_MAX || size < UINT64_C(1) << 38);
}

struct in *
in_unpack(struct in *from)
{
	for (int steps = 0; steps < 16; steps++) {
		struct in *next;
		const uint8_t *p;
		size_t n;

		(void)in_look(from, 104);
		p = from->p;
		if ((n = from->n) < 3)
			break;
#define IS(mark) (n >= sizeof(mark) - 1 && !memcmp(p, mark, sizeof(mark) - 1))
		if (IS("\x1f\x8b\x08") && n >= 10 && !(p[3] & 0xe0))
			next = in_gzip(from);
		else if (IS("BZh") && n >= 10 && p[3] >= '1' && p[3] <= '9' &&
		    (!memcmp(p + 4, "1AY&SY", 6) || !memcmp(p + 4, "\x17rE8P\x90", 6)))
			next = in_bzip2(from);
		else if (IS("\xfd" "7zXZ\0"))
			next = in_lzma_any(from, "xz");
		else if (IS("\x28\xb5\x2f\xfd"))
			next = in_zstd(from);
		else if (IS("LZIP\0") || IS("LZIP\1"))
			next = in_lzma_any(from, "lzip");
		else if (IS("\x04\x22\x4d\x18") || IS("\x02\x21\x4c\x18"))
			next = in_lz4(from);
		else if (n > 7 && p[0] >> 4 == 5 && !memcmp(p + 1, "\x2a\x4d\x18", 3))
			/* Something that zstd and lz4 skip, so what comes after? */
			next = n > 12 + (size_t)le32(p + 4) && !memcmp(p + 8 +
			    le32(p + 4), "\x04\x22\x4d\x18", 4) ? in_lz4(from) :
			    in_zstd(from);
		else if (IS("\x1f\x9d") && p[2] >> 5 != 3)
			next = in_compress(from);
		else if (IS("\xed\xab\xee\xdb") && n >= 104) {
			if (!rpm_start(from))
				break;
			continue;
		} else if (IS("\x89LZO\0\r\n\x1a\n"))
			next = in_program(from, "lzop -d");
		else if (IS("LRZI"))
			next = in_program(from, "lrzip -d -q");
		else if (IS("GRZipII"))
			next = in_program(from, "grzip -d");
		else if (n >= 14 && looks_like_lzma(p))
			next = in_lzma_any(from, "lzma");
		else if (!(next = text_start(from)))
			break;
		from = next;
	}
	return from;
}
