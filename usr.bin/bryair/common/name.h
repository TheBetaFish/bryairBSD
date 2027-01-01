/* SPDX-License-Identifier: 0BSD */
#ifndef NAME_H
#define NAME_H

#include <sys/param.h>

#include <stdbool.h>
#include <string.h>

/* Names with other letters can't be accounts, and would only do harm in the log or on a
 * command line. */
static inline bool
name_fits(const char *name)
{
	for (const char *p = name; *p; p++)
		if (*p <= ' ' || *p > '~' || *p == ':' || *p == '/')
			return false;
	return *name && *name != '-' && strlen(name) < MAXLOGNAME;
}

#endif
