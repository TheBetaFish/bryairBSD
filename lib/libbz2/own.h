/* SPDX-License-Identifier: 0BSD */
/* What the files of this library share */
#ifndef OWN_H
#define OWN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "bzlib.h"

#pragma GCC visibility push(hidden)

enum {
	LONGEST = 20,		/* code, that a file may have */
	TABLES = 6,
	PIECE = 50,		/* symbols that one table is for */
	SYMBOLS = 258,		/* 256 bytes, less one, RUNA, RUNB and the end */
	PIECES = 900000 / PIECE + 2
};

#define BLOCK_MAGIC	UINT64_C(0x314159265359)
#define END_MAGIC	UINT64_C(0x177245385090)

extern uint32_t crc_table[256];
void crc_make(void);

static inline uint32_t
crc_byte(uint32_t crc, uint8_t b)
{
	return crc << 8 ^ crc_table[crc >> 24 ^ b];
}

void *own_get(bz_stream *s, size_t n);
void own_free(bz_stream *s, void *p);
void count_in(bz_stream *s, unsigned n);
void count_out(bz_stream *s, unsigned n);

/* Writes the last column of all turns of text in order into last, and returns which of
 * them is the text itself. room is for 3 / 2 * n numbers. */
int sort_turns(const uint8_t *text, int n, uint8_t *last, int32_t *room);

#pragma GCC visibility pop
#endif
