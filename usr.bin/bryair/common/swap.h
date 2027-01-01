/* SPDX-License-Identifier: 0BSD */
/*
 * What update and bryair-apply share. An update is prepared by update in $NEW:
 *   tree/...   the files as they'll be, with their owners and permissions
 *   plan       what to do with them
 *   index      the list of what's in that version
 * At the next start, bryair-apply puts them in their places and the ones that were
 * there in $OLD, in the same way, so that it can be undone. $STEP says how far this
 * is, for the boot loader, too, which counts the tries in it.
 */
#ifndef SWAP_H
#define SWAP_H

#include <sys/types.h>

#include <limits.h>
#include <stdbool.h>
#include <stdio.h>

#define UPDATES	"/var/db/update"
#define NEW	UPDATES "/new"
#define OLD	UPDATES "/old"
#define STEP	UPDATES "/step"
#define INDEX	UPDATES "/index"

/* Everything is looked for below this folder: "" or, for tests, another one */
extern const char *below;
/* Where "path" is. There are 8 of these at once. */
const char *at(const char *format, ...) __attribute__((format(printf, 1, 2)));

enum what {
	PUT,			/* a file that replaces one */
	ADD,			/* one that wasn't there */
	GONE,			/* one that is there no more */
	FOLDER
};
struct line {
	enum what what;
	unsigned mode, uid, gid;	/* of a folder */
	unsigned long flags, before;	/* of a file, and of the one before */
	char path[PATH_MAX];
};
/* false at the end, or if it's not a plan. */
bool plan_read(FILE *f, struct line *l);
void plan_write(FILE *f, const struct line *l);

/* "ready", "trying", "undo", "good", "undone", "failed" */
const char *step_get(void);
bool step_set(const char *step);

bool folders_for(const char *path);	/* make the ones that it's in */
bool remove_all(const char *path);	/* also if nothing is there */
bool flags_set(const char *path, unsigned long flags);
/* Where the computer could go off at any time: is it really on the disk? */
bool on_disk(const char *path);

#endif
