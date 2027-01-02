/* SPDX-License-Identifier: 0BSD */
/* The same with files: first as the manual has it for stdio, then like zlib's gzopen */
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "own.h"

struct file {
	FILE *f;
	bz_stream s;
	bool writing, ready;
	int error;
	char buf[BZ_MAX_UNUSED];
};

static void
set(int *to, struct file *b, int error)
{
	if (to)
		*to = error;
	if (b)
		b->error = error;
}

/* ---- Writing ---- */

BZFILE *
BZ2_bzWriteOpen(int *error, FILE *f, int level, int verbosity, int work)
{
	struct file *b = NULL;
	int e;

	set(error, NULL, BZ_OK);
	if (!f || level < 1 || level > 9 || work < 0 || work > 250 ||
	    verbosity < 0 || verbosity > 4)
		e = BZ_PARAM_ERROR;
	else if (ferror(f))
		e = BZ_IO_ERROR;
	else if (!(b = calloc(1, sizeof(*b))))
		e = BZ_MEM_ERROR;
	else
		e = BZ2_bzCompressInit(&b->s, level, verbosity, work);
	if (e != BZ_OK) {
		free(b);
		set(error, NULL, e);
		return NULL;
	}
	b->f = f;
	b->writing = b->ready = true;
	return b;
}

/* Goes on until it's done with what there is. */
static int
pack(struct file *b, int action)
{
	int e;

	do {
		size_t n;

		b->s.next_out = b->buf;
		b->s.avail_out = sizeof(b->buf);
		e = BZ2_bzCompress(&b->s, action);
		if (e < 0)
			return e;
		n = sizeof(b->buf) - b->s.avail_out;
		if (n && fwrite(b->buf, 1, n, b->f) != n)
			return BZ_IO_ERROR;
	} while (action == BZ_RUN ? b->s.avail_in > 0 :
	    e != (action == BZ_FINISH ? BZ_STREAM_END : BZ_RUN_OK));
	return BZ_OK;
}

void
BZ2_bzWrite(int *error, BZFILE *file, void *buf, int n)
{
	struct file *b = file;
	int e = BZ_OK;

	if (!b || !buf || n < 0)
		e = BZ_PARAM_ERROR;
	else if (!b->writing)
		e = BZ_SEQUENCE_ERROR;
	else if (ferror(b->f))
		e = BZ_IO_ERROR;
	else if (n) {
		b->s.next_in = buf;
		b->s.avail_in = (unsigned)n;
		e = pack(b, BZ_RUN);
	}
	set(error, b, e);
}

void
BZ2_bzWriteClose64(int *error, BZFILE *file, int abandon, unsigned *in_lo,
    unsigned *in_hi, unsigned *out_lo, unsigned *out_hi)
{
	struct file *b = file;
	int e = BZ_OK;

	if (in_lo)
		*in_lo = 0;
	if (in_hi)
		*in_hi = 0;
	if (out_lo)
		*out_lo = 0;
	if (out_hi)
		*out_hi = 0;
	if (!b) {
		set(error, NULL, BZ_OK);
		return;
	}
	if (!b->writing) {
		set(error, b, BZ_SEQUENCE_ERROR);
		return;
	}
	if (ferror(b->f))
		e = BZ_IO_ERROR;
	else if (!abandon && b->error == BZ_OK) {
		b->s.avail_in = 0;
		e = pack(b, BZ_FINISH);
		if (e == BZ_OK && fflush(b->f))
			e = BZ_IO_ERROR;
	}
	if (in_lo)
		*in_lo = b->s.total_in_lo32;
	if (in_hi)
		*in_hi = b->s.total_in_hi32;
	if (out_lo)
		*out_lo = b->s.total_out_lo32;
	if (out_hi)
		*out_hi = b->s.total_out_hi32;
	(void)BZ2_bzCompressEnd(&b->s);
	free(b);
	set(error, NULL, e);
}

void
BZ2_bzWriteClose(int *error, BZFILE *b, int abandon, unsigned *in, unsigned *out)
{
	BZ2_bzWriteClose64(error, b, abandon, in, NULL, out, NULL);
}

/* ---- Reading ---- */

BZFILE *
BZ2_bzReadOpen(int *error, FILE *f, int verbosity, int little, void *unused, int n)
{
	struct file *b = NULL;
	int e;

	set(error, NULL, BZ_OK);
	if (!f || (little != 0 && little != 1) || verbosity < 0 || verbosity > 4 ||
	    (!unused && n) || n < 0 || n > BZ_MAX_UNUSED)
		e = BZ_PARAM_ERROR;
	else if (ferror(f))
		e = BZ_IO_ERROR;
	else if (!(b = calloc(1, sizeof(*b))))
		e = BZ_MEM_ERROR;
	else
		e = BZ2_bzDecompressInit(&b->s, verbosity, little);
	if (e != BZ_OK) {
		free(b);
		set(error, NULL, e);
		return NULL;
	}
	b->f = f;
	b->ready = true;
	if (n)
		memcpy(b->buf, unused, (size_t)n);
	b->s.next_in = b->buf;
	b->s.avail_in = (unsigned)n;
	return b;
}

void
BZ2_bzReadClose(int *error, BZFILE *file)
{
	struct file *b = file;

	if (b && b->writing) {
		set(error, b, BZ_SEQUENCE_ERROR);
		return;
	}
	set(error, NULL, BZ_OK);
	if (!b)
		return;
	if (b->ready)
		(void)BZ2_bzDecompressEnd(&b->s);
	free(b);
}

int
BZ2_bzRead(int *error, BZFILE *file, void *buf, int n)
{
	struct file *b = file;

	if (!b || !buf || n < 0) {
		set(error, b, BZ_PARAM_ERROR);
		return 0;
	}
	if (b->writing) {
		set(error, b, BZ_SEQUENCE_ERROR);
		return 0;
	}
	set(error, b, BZ_OK);
	if (!n)
		return 0;
	b->s.next_out = buf;
	b->s.avail_out = (unsigned)n;
	for (;;) {
		size_t got = 1;
		int e;

		if (!b->s.avail_in) {
			got = fread(b->buf, 1, sizeof(b->buf), b->f);
			if (ferror(b->f)) {
				set(error, b, BZ_IO_ERROR);
				return 0;
			}
			b->s.next_in = b->buf;
			b->s.avail_in = (unsigned)got;
		}
		e = BZ2_bzDecompress(&b->s);
		if (e != BZ_OK && e != BZ_STREAM_END) {
			set(error, b, e);
			return 0;
		}
		if (e == BZ_STREAM_END || !b->s.avail_out) {
			set(error, b, e);
			return n - (int)b->s.avail_out;
		}
		if (!got) {
			set(error, b, BZ_UNEXPECTED_EOF);
			return 0;
		}
	}
}

void
BZ2_bzReadGetUnused(int *error, BZFILE *file, void **unused, int *n)
{
	struct file *b = file;

	if (!b || !unused || !n)
		set(error, b, BZ_PARAM_ERROR);
	else if (b->error != BZ_STREAM_END)
		set(error, b, BZ_SEQUENCE_ERROR);
	else {
		set(error, b, BZ_OK);
		*n = (int)b->s.avail_in;
		*unused = b->s.next_in;
	}
}

/* ---- The easy way ---- */

static BZFILE *
easy_open(const char *path, int fd, const char *mode)
{
	bool writing = false, little = false;
	int level = 9, e;
	FILE *f;
	BZFILE *b;

	if (!mode)
		return NULL;
	for (; *mode; mode++) {
		if (*mode == 'r')
			writing = false;
		else if (*mode == 'w')
			writing = true;
		else if (*mode == 's')
			little = true;
		else if (*mode >= '1' && *mode <= '9')
			level = *mode - '0';
	}
	if (fd >= 0)
		f = fdopen(fd, writing ? "w" : "r");
	else if (!path || !*path)
		f = writing ? stdout : stdin;
	else
		f = fopen(path, writing ? "we" : "re");
	if (!f)
		return NULL;
	b = writing ? BZ2_bzWriteOpen(&e, f, level, 0, 0) :
	    BZ2_bzReadOpen(&e, f, 0, little, NULL, 0);
	if (!b && f != stdin && f != stdout)
		(void)fclose(f);
	return b;
}

BZFILE *
BZ2_bzopen(const char *path, const char *mode)
{
	return easy_open(path, -1, mode);
}

BZFILE *
BZ2_bzdopen(int fd, const char *mode)
{
	return fd < 0 ? NULL : easy_open(NULL, fd, mode);
}

int
BZ2_bzread(BZFILE *b, void *buf, int n)
{
	int e, got;

	if (((struct file *)b)->error == BZ_STREAM_END)
		return 0;
	got = BZ2_bzRead(&e, b, buf, n);
	return e == BZ_OK || e == BZ_STREAM_END ? got : -1;
}

int
BZ2_bzwrite(BZFILE *b, void *buf, int n)
{
	int e;

	BZ2_bzWrite(&e, b, buf, n);
	return e == BZ_OK ? n : -1;
}

int
BZ2_bzflush(BZFILE *b)
{
	(void)b;		/* As the manual says: it does nothing. */
	return 0;
}

void
BZ2_bzclose(BZFILE *file)
{
	struct file *b = file;
	FILE *f;
	int e;

	if (!b)
		return;
	f = b->f;
	if (b->writing)
		BZ2_bzWriteClose(&e, b, 0, NULL, NULL);
	else
		BZ2_bzReadClose(&e, b);
	if (f != stdin && f != stdout)
		(void)fclose(f);
}

const char *
BZ2_bzerror(BZFILE *b, int *number)
{
	static const char *const names[] = {
		"OK", "SEQUENCE_ERROR", "PARAM_ERROR", "MEM_ERROR", "DATA_ERROR",
		"DATA_ERROR_MAGIC", "IO_ERROR", "UNEXPECTED_EOF", "OUTBUFF_FULL",
		"CONFIG_ERROR"
	};
	int e = ((struct file *)b)->error;

	if (e > 0)
		e = 0;
	*number = e;
	return names[-e];
}
