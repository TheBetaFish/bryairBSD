/* SPDX-License-Identifier: 0BSD */
/*
 * The list of everything in a version, which tools/bryair/release.py makes. It's
 * the signature (64 bytes, Ed25519) of what follows, which is text that gzip has
 * packed. Its first line is "bryairBSD 1 SECONDS NAME", with when it was built,
 * and the others have parts with tabs in between:
 *
 *   f MODE UID GID FLAGS SIZE SHA256 AT PACKED PATH	a file; AT and PACKED are
 *			where it is in bryairBSD.files, and how big there
 *   h MODE UID GID FLAGS SIZE SHA256 0 0 PATH FIRST	another name of a file
 *   l MODE UID GID FLAGS 0 - 0 0 PATH TARGET	a link
 *   d MODE UID GID FLAGS 0 - 0 0 PATH		a folder
 *   u NAME UID GID HOME SHELL TEXT		a user that the system needs
 *   g NAME GID					and a group
 *
 * They are in the order in which they get replaced.
 */
#ifndef INDEX_H
#define INDEX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct entry {
	char kind;
	bool own;		/* people can change it, and then it stays */
	unsigned mode, uid, gid;
	unsigned long flags;
	uint64_t size, where, packed;
	uint8_t sum[32];
	char *path, *to;
};

struct index {
	int64_t built;
	char *name;
	struct entry *e;
	size_t n;
	struct entry **by_path;	/* in the order of their names */
	char *text;		/* all the names are in here */
	char **accounts;	/* lines with "u" and "g" */
	size_t naccounts;
};

/* NULL if it worked, or else what's wrong */
const char *index_read(struct index *x, const void *file, size_t size);
void index_free(struct index *x);
struct entry *index_find(const struct index *x, const char *path);
/* Did one of the people in this folder's *.pub files make it? 1 if so, 0 if not,
 * -1 if the folder has no such file */
int index_signed(const void *file, size_t size, const char *folder);

#endif
