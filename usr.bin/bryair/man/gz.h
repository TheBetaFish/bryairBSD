/* SPDX-License-Identifier: 0BSD */
#ifndef GZ_H
#define GZ_H
#include <stddef.h>

/* What's in a file that gzip made, or NULL. There's a zero after it. */
char *gunzip(const void *, size_t, size_t *);
#endif
