/* SPDX-License-Identifier: 0BSD */
/* /etc/gettytab: how to treat which kind of terminal. What an entry doesn't say is in the
 * one that's called "default". */
#ifndef TABLE_H
#define TABLE_H

#include <stdbool.h>

/* False if there's no such entry. Then there's only the default. */
bool table_open(const char *type);
bool table_has(const char *what);
/* False if it isn't there */
bool table_number(const char *what, long *n);
/* NULL if it isn't there. It's not to be freed. */
const char *table_text(const char *what);

#endif
