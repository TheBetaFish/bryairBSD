/* SPDX-License-Identifier: 0BSD */
/* Bytes that come in and go out through any number of steps, such as unpacking */
#ifndef FLOW_H
#define FLOW_H

#include <sys/types.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define KNOWN(a) (sizeof(a) / sizeof((a)[0]))

/* These end the program if there's no memory. */
void *get(size_t n);			/* zeros */
void *get_more(void *p, size_t n);
char *copy(const char *s);
char *copy_n(const char *s, size_t n);
char *text(const char *format, ...) __attribute__((format(printf, 1, 2)));

struct bytes {
	uint8_t *p;
	size_t n, room;
};
void bytes_add(struct bytes *b, const void *p, size_t n);

/* Reading. Each one has a piece of its bytes at p, and gets the next with more(). */
struct in {
	const uint8_t *p, *start;
	size_t n;

	/* Sets p and n. Returns false at the end, or with error set. */
	bool (*more)(struct in *);
	void (*close)(struct in *);
	struct in *from;
	void *state;
	const char *name;		/* of what was undone, as tar -tv says it */
	const char *error;
	uint64_t done;			/* Bytes before start */
	uint8_t *seam;			/* Where two pieces are put together */
	size_t seam_room;
	int fd;				/* -1 unless it's a file itself */
	bool can_seek;
};

/* Looks at the next n bytes, or as many as there are: p and n have them. */
bool in_look(struct in *in, size_t n);
/* The same, and the last BEHIND bytes before p stay there. So one can take too many,
 * and go back. */
enum { BEHIND = 8 };
bool in_look_on(struct in *in, size_t n);
bool in_next(struct in *in);		/* False if there's nothing more */
size_t in_read(struct in *in, void *to, size_t n);
uint64_t in_skip(struct in *in, uint64_t n);
bool in_seek(struct in *in, uint64_t to);
void in_close(struct in *in);		/* and all it comes from */
struct in *in_new(struct in *from, const char *name, bool (*more)(struct in *),
    void (*close)(struct in *), size_t state);
struct in *in_file(int fd, const char *name);
struct in *in_memory(const void *p, size_t n);
/* A part of one that can seek, which stays open. */
struct in *in_part(struct in *of, uint64_t at, uint64_t n);
/* The same if it's a file already; else all is put into one without a name. */
struct in *in_seekable(struct in *in);
int file_for_now(void);			/* Nobody else sees it, and it goes by itself. */

static inline uint64_t
in_place(const struct in *in)
{
	return in->done + (uint64_t)(in->p - in->start);
}

static inline void
in_pass(struct in *in, size_t n)
{
	in->p += n;
	in->n -= n;
}

static inline int
in_byte(struct in *in)
{
	if (!in->n && !in_next(in))
		return -1;
	in->n--;
	return *in->p++;
}

/* Looks at the start, and unpacks whatever is known, also more than once. */
struct in *in_unpack(struct in *from);
struct in *in_program(struct in *from, const char *command);

/* Single steps. raw ones have no header around them. */
struct in *in_gzip(struct in *from);
struct in *in_inflate(struct in *from, bool big);
struct in *in_bzip2(struct in *from);
struct in *in_lzma_any(struct in *from, const char *name);
struct in *in_lzma_raw(struct in *from, void *filters, uint64_t size);
struct in *in_zstd(struct in *from);
struct in *in_lz4(struct in *from);
struct in *in_compress(struct in *from);

/* Writing */
struct out {
	void (*write)(struct out *, const uint8_t *, size_t);
	void (*finish)(struct out *);
	struct out *to;
	void *state;
	uint64_t n;			/* What came in */
};

void out_write(struct out *out, const void *p, size_t n);
void out_zeros(struct out *out, uint64_t n);
void out_finish(struct out *out);	/* and all it goes to */
struct out *out_new(struct out *to, void (*write)(struct out *, const uint8_t *,
    size_t), void (*finish)(struct out *), size_t state);
/* Writes whole blocks, if that isn't 0; the last is only filled up if it's asked for. */
struct out *out_file(int fd, const char *name, size_t block, bool fill_up);
struct out *out_bytes(struct bytes *b);
struct out *out_program(struct out *to, const char *command);
struct out *out_gzip(struct out *to, int level, bool with_time);
struct out *out_deflate(struct out *to, int level);
struct out *out_bzip2(struct out *to, int level);
struct out *out_lzma(struct out *to, const char *kind, int level, int threads);
struct out *out_lzma_raw(struct out *to, void *filters);
struct out *out_lz4(struct out *to, int level);
struct out *out_compress(struct out *to);
struct out *out_text(struct out *to, bool base64, const char *name);

/* ---- Numbers ---- */

uint32_t crc32_add(uint32_t crc, const void *p, size_t n);

struct xxh {
	int size;			/* 4 for XXH32, and 8 for XXH64 */
	uint64_t v[4], n;
	uint8_t rest[32];
};
void xxh_start(struct xxh *h, int size);
void xxh_add(struct xxh *h, const void *p, size_t n);
uint32_t xxh_end(struct xxh *h);

static inline uint32_t
le16(const uint8_t *p)
{
	return (uint32_t)(p[0] | p[1] << 8);
}

static inline uint32_t
le32(const uint8_t *p)
{
	return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static inline uint64_t
le64(const uint8_t *p)
{
	return le32(p) | (uint64_t)le32(p + 4) << 32;
}

static inline uint32_t
be32_at(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static inline void
to_le(uint8_t *p, uint64_t v, int bytes)
{
	for (int i = 0; i < bytes; i++)
		p[i] = (uint8_t)(v >> (8 * i));
}

/* ---- Messages ---- */

extern int status;
void complain(const char *format, ...) __attribute__((format(printf, 1, 2)));
_Noreturn void die(const char *format, ...) __attribute__((format(printf, 1, 2)));

#endif
