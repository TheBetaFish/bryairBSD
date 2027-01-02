/* SPDX-License-Identifier: 0BSD */
#include <stdlib.h>

#include "own.h"

uint32_t crc_table[256];

/* The same as in Ethernet, but with the highest bit first */
void
crc_make(void)
{
	if (crc_table[1])
		return;
	for (uint32_t i = 256; i-- > 0;) {	/* 1 comes last but one. */
		uint32_t c = i << 24;

		for (int k = 0; k < 8; k++)
			c = c << 1 ^ (c >> 31 ? 0x04c11db7 : 0);
		__atomic_store_n(&crc_table[i], c, __ATOMIC_RELEASE);
	}
}

void *
own_get(bz_stream *s, size_t n)
{
	return s->bzalloc ? s->bzalloc(s->opaque, (int)n, 1) : malloc(n);
}

void
own_free(bz_stream *s, void *p)
{
	if (!p)
		return;
	if (s->bzfree)
		s->bzfree(s->opaque, p);
	else
		free(p);
}

void
count_in(bz_stream *s, unsigned n)
{
	s->next_in += n;
	s->avail_in -= n;
	if ((s->total_in_lo32 += n) < n)
		s->total_in_hi32++;
}

void
count_out(bz_stream *s, unsigned n)
{
	s->next_out += n;
	s->avail_out -= n;
	if ((s->total_out_lo32 += n) < n)
		s->total_out_hi32++;
}

const char *
BZ2_bzlibVersion(void)
{
	/* Programs look at the number, and this does what that version does. */
	return "1.0.8, bryairBSD";
}
