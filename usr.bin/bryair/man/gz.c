/* SPDX-License-Identifier: 0BSD */
/* Pages are compressed, one after another in a file if need be. */
#include <stdlib.h>

#include "base.h"
#include "gz.h"

#define MOST	(64 << 20)

char *
gunzip(const void *in, size_t n, size_t *size)
{
	struct gunzip *g = gunzip_new();
	struct buf out = { 0 };
	bool ok = gunzip_more(g, in, n, &out, MOST) && gunzip_done(g);

	buf_add(&out, "", 0);
	gunzip_free(g);
	if (!ok) {
		buf_free(&out);
		return NULL;
	}
	*size = out.n;
	return out.p;
}
