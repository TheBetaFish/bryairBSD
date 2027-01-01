/* SPDX-License-Identifier: 0BSD */
/* Jails, with the kernel's own calls: jail_set(2) and jail_get(2) */
#ifndef JAILS_H
#define JAILS_H

#include <sys/param.h>
#include <sys/jail.h>

/* One thing to say about a jail. One that's only on has no value. */
struct jail_part {
	const char *name;
	const void *value;
	size_t size;
};
#define JAIL_ON(name)		{ name, NULL, 0 }
#define JAIL_TEXT(name, text)	{ name, text, strlen(text) + 1 }
#define JAIL_NUMBER(name, n)	{ name, &(const int){ n }, sizeof(int) }

enum { JAIL_PARTS = 32, JAIL_WHY = 256 };

/* The ID, or -1, and why in the kernel's words, if it has some */
int jail_make(const struct jail_part *parts, size_t n, int flags,
    char why[JAIL_WHY]);
/* The ID of the one by that name or number, or -1 */
int jail_find(const char *word);
/* Returns 0, or -1 if there's none */
int jail_name(int id, char name[MAXHOSTNAMELEN]);

#endif
